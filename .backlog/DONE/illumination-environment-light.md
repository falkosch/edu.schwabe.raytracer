# Environment light: controls, HDR images, a physical sky, portals

Carved out of `.backlog/illumination-environment-light.md` part by part; the last one (9) finished the item.

## 1. Rotation and brightness

- `BackgroundModel`, the scene files (`scene.schema.json`, left out at their defaults), the explorer's Environment
  group: a rotation in degrees (about y at least; all three angles for a tilted panorama) and a brightness that
  multiplies the image's radiance.
- `EnvironmentShader` turns the direction into the image's frame before `environmentCoordinates`. The sampler stays in
  that frame, its sampled directions turned back and its density looked up with turned directions: dragging the rotation
  or the brightness then doesn't rebuild the grid (about 30 ms for a large image). The densities don't depend on the
  brightness.
- Today every change of the background builds a new `EnvironmentShader` (`SceneCompiler::setBackground`): update the
  existing one where only these two change.

### Resolution

- `BackgroundModel::rotation` (`Float3`, degrees about x, y and z, as an object's: `orientationOf`, moved out of
  `light_compilation.cpp` into `orientation_of.h`) and `brightness` (a plain factor, 1 the image as it is); its `==`
  compares by hand now (`BackgroundModel.cpp`). The scene files' `"rotation"` and `"brightness"` in `environment`,
  written only where they differ from the defaults; the schema has both.
- `EnvironmentShader` keeps the orientation (world directions into the image's frame by its transpose, the sampled
  directions back by it, nothing done at the identity) and the brightness (on `rgb`, `irradiance` and `black`, not on
  the densities). Its sampler is a `shared_ptr`: the constructor from another shader with a new orientation and
  brightness shares it. `shows(image, projection, horizonRadius)` tells `SceneCompiler::setBackground` when to take
  that constructor. `sampleDirections`, `density` and `black` take the sampler's place in `SceneShader` and `Raytracer`.
- The readout (the open question below): `EnvironmentSampler::irradiance(normal)` integrates the cells' mean
  luminances times the cosine (the azimuths' terms per column block in `Float8` lanes, the densities gathered),
  `EnvironmentShader::irradiance` turns the normal and brightens it, and `SceneCompiler::environmentLight()` publishes
  the irradiance on +y over pi (any thread, under the infos' mutex). The explorer shows it under Rotation and Brightness
  ("a white surface facing up to ..."), in the lights' units.
- Tests: `EnvironmentShader_test` `aTurnedEnvironmentShowsWhatTheUnturnedShowsTheOtherWay` (radiance, density, sampled
  directions and irradiance of a turned 8 x 4 image against the unturned one) and
  `brightnessScalesTheRadianceNotTheDensities`; `EnvironmentSampler_test` `itsIrradianceIsTheCosineWeighedIntegral`;
  `BackgroundModel_test`; the scene file round trips and the schema with a rotation and a brightness.
- The Shading scene renders byte-identical, its counters the same (against HEAD 0f11b8cf).

## 2. HDR images

- `Resources` loads PFM (`HDRImage::loadPFM`) and Radiance `.hdr` (`HDRImage::loadHDR` from
  `DONE/raytracing-hdr-export-formats.md`, its reading half) for backgrounds, OpenEXR (`HDRImage::loadEXR`, from there
  too). The name in a scene file gets its extension for these (`"sky.hdr"`); a name without one stays a `.ppm`, so
  that the existing files keep their meaning. The explorer lists them all (`SceneExplorer`'s
  `listDirectory("textures", ".ppm")`).
- They are scene-linear: no sRGB decoding. Infinite, negative and NaN texels are clamped on loading.
- Materials can take them too (an emittance map), the same lookup.
- Check the noise with a sun in the image: 0.53 degrees across, 6 texels of a 4096 x 2048 map, 3 cells of the sampler's
  finest grid (2048 columns).
- Large images don't belong in the repository: a small generated one (a soft sky with a sun) for the tests and a test
  scene, as the gobos and IES profiles are.

### Resolution

- `Resources::getTexture` and `getLinearTexture` replace `getPPM` and `getLinearPPM`: `.pfm`, `.hdr` and `.exr` (any
  case) load by their loaders, scene-linear for both, cached by the file; any other name is a `.ppm` with or without
  its extension (cached by the name without it, so `"grey"` and `"grey.ppm"` are one image). `clampTexels`
  (`common/clamp_texels.h`): NaN and negative channels to 0, the positive infinity to the image's largest finite
  channel (0 where there is none). The scene compiler takes them for backgrounds and material channels alike; the
  explorer lists the `.ppm` files without and the others with their extension; the schema and the models' comments say
  so.
- `data/textures/sunny_sky.hdr` (512 x 256, 93 KB, run-length encoded RGBE; `data/.gitignore` ignores `textures/*`
  but it): a soft sky with a sun of 0.53 degrees at 35 degrees of elevation, the sun's disc integrated per texel, the
  ground's radiance an albedo of about 0.2 times the sky's and the sun's irradiance. It lights a white surface facing up
  to 1.09 (0.69 the sun). The generator (a Python script, as the gobos' and IES profiles' are) stays out of the
  repository. The Outdoors scene (`scenes/outdoors.json`, in the catalog as `outdoors`) is lit by it alone.
- Tests: `clamp_texels_test`, `Resources_test` (a PFM with an infinite, a NaN and a negative channel, loaded once by
  either function; a PPM with and without its extension, in any case), `SceneShader_test`
  `aSunInTheEnvironmentLightsAsADirectionalLightOfItsSize` (a sun of 0.1 radians at the zenith of a 1024 x 512 map,
  each row's share of the disc by its solid angle: the same light as a directional light of that size within 2 %, the
  same penumbra beside a sphere within 0.05, the explorer's irradiance within 2 %), `SceneCompiler_test`
  `environmentImagesLightTheSceneByTheirBrightness` (the generated sky's 1.09; the same turned about the vertical, twice
  as bright twice that, upside down its ground's light, nothing where the image doesn't load).
- The noise check, previews of the Outdoors scene, the noise metric of `DONE/rendering-distribution-noise.md` (the root
  of the per-pixel variance across seeds 0 to 3, in 8-bit display values; raw: `--denoise=0`), the sky at 512 x 256,
  at 4096 x 2048 (the sun 6 texels across), and the sky without its disc plus a directional light of the sun's size and
  light:

  | Crop          | 512 raw | 4096 raw | directional raw | 512 denoised | directional denoised |
  |---------------|---------|----------|-----------------|--------------|----------------------|
  | whole image   | 6.34    | 4.91     | 1.49            | 0.83         | 0.40                 |
  | chalk sphere  | 5.99    | 4.77     | 1.76            | 1.31         | 0.53                 |
  | gold sphere   | 7.10    | 6.28     | 4.41            | 1.61         | 1.07                 |
  | shadows       | 7.95    | 6.69     | 4.03            | 1.40         | 0.87                 |
  | sunlit ground | 7.17    | 5.39     | 0.46            | 0.64         | 0.24                 |

  The means agree within 0.5 % (the whole image 174.7, 175.3 and 175.7 undenoised). The finer map is the less noisy
  one. Against the directional light, the image's sun is noisy: the open file has the cause and the remedies.

## 3. A physical sky with its sun

- A new `BackgroundKind::Sky`: the sun's elevation and azimuth, the turbidity (haze), the ground's colour (its albedo
  brightens the sky, and it fills the lower hemisphere) and a brightness.
- The model: Hosek and Wilkie 2012, "An Analytic Model for Full Spectral Sky-Dome Radiance", and their solar radiance
  function (2013) for the sun: small tables compiled in. Wilkie et al. 2021, "A Fitted Radiance and Attenuation Model
  for Realistic Atmospheres" (https://cgg.mff.cuni.cz/publications/skymodel-2021/), adds the sky after sunset, the
  observer's altitude and polarisation, but loads a data file (a smaller one for ground level): a later step.
- Spectral by itself: evaluated at the context's wavelengths, not upsampled from RGB as images are. The 2012 model ends
  at 720 nm, the renderer at 780: hold or extrapolate the end, where the eye hardly sees.
- The sky without the sun is smooth: the sampler's coarsest grid does. The sun is a directional light with its angular
  radius (0.27 degrees) and spectrum, derived from the sky's values so that the two always match.
- The sun's disc must show in the background, in mirrors and to glossy rays, weighed against its shadow rays.
  Directional lights have no emitter so far (`LightInfo::direction`).
- `SceneShader::environment()` returns an `EnvironmentShader`: images and the sky need a common type (the radiance
  towards a direction, the sampler).
- Units: the model's absolute radiances are far from the lights' brightness. Brightness 1 should light a white surface
  facing up to white by the sun and the sky together, keeping their ratio.

### Resolution

- `BackgroundKind::Sky` with the place and the time on the planet (see below), the turbidity (1 to 10), the ground's
  colour and the brightness: scene model, schema, reader and writer (`{"sky": {...}}`), the explorer's rows with the
  sun's position and the light as readouts, and the scene Clear Sky (`clear-sky`: the Outdoors objects under the sky of
  a spring morning at 48 degrees north, April 6 at 9:45, the sun at 39 degrees).
- The sun's place (the user, 2026-12-10: setting the sun's elevation and azimuth moved the sun around the scene, while
  the planet's turn and its orbit, with its axial tilt, put it there, and not on a clean circle). The controls are the
  latitude, the day of the year, the local mean solar time, the axial tilt (0 to 180 degrees, the Earth's 23.44) and
  where north lies in the scene; the elevation and the azimuth are readouts. `scenemodel::sunPosition`: the Earth's
  orbit as an ellipse (Kepler's equation, the elements of 2000), the tilt between orbit and equator, the turn by the
  mean sun, so that noon wanders by the equation of time (-14.2 minutes on February 11, +16.4 on November 3) and the
  noon sun draws the analemma; beyond 90 degrees the planet turns against its orbit. Within 0.006 degrees of the
  Astronomical Almanac's formula. The orbit's eccentricity and perihelion stay the Earth's (not controls).
- `sky::HosekWilkieSky`: the 2012 spectral model and the 2013 solar radiance, version 1.4a, their coefficients compiled
  in (`hosek_wilkie_data.cpp`, 33066 values converted by script from `ArHosekSkyModelData_Spectral.h`, with their BSD
  notice). Evaluated per direction in the 11 bands (two `Float8` blocks, one `acos`), at the context's wavelengths
  linear between the bands and held beyond 720 nm (the reference falls to 0 at 760). The ground's colour gives an
  albedo per band (a Smits reflectance); below the horizon the ground, Lambertian, lit by the sky and the sun.
- The sun: a directional light of the reference's radius (0.255 degrees) whose spectrum is the solar radiance times its
  limb darkening's mean over the disc times the disc's solid angle (`EmitterKind::Tabulated`,
  `spectral::TabulatedSpectrum`). The scene model adds it after the lights and changes it in place.
- Its disc: `LightInfo::showsDisc` shows it in the background (`SpectralContext::discs`, its emittance spread evenly
  over its cone) to the rays that aren't glossy: the camera, mirrors and refraction see it, and mirrors leave the
  highlight to it. Glossy and diffuse rays skip it: the directional light's highlight (the lobe widened by the cone) and
  shadow rays give its light there, without noise, instead of weighing the glossy rays against its shadow rays (the
  item asked for that; the widened lobe had no noise to remove). A mirror's reflection of the disc is smaller than a
  pixel on curved mirrors and shows only where a ray finds it.
- `EnvironmentLight`, the common base of `EnvironmentShader` and `SkyShader`: the radiance, the orientation, the
  brightness and the sampler. The sky's azimuth is the orientation, so turning or brightening a sky keeps its model and
  sampler (the coarsest grid, 256 columns: the sky without the sun is smooth).
- Units: first normalized per elevation (brightness 1 lit a white surface facing up to white whatever the elevation),
  which a time of day contradicts: the evening would be as bright as noon. Now an exposure of the model's absolute
  radiances: 1 shows a white surface facing up white under 100000 lux (`SkyShader::WhiteIlluminance`, a clear noon with
  the sun overhead; the model gives 101000 lux there at turbidity 3, 57000 at 35 degrees, 8400 at 5, 2300 at 0). The
  readout gives the light in the lights' units and in lux. Clear Sky takes brightness 1.6 to keep its look.
- Night: the model has no twilight (elevations from 0), and a sun below the horizon would light the scene from below.
  Below the horizon the sun is off (no disc, intensity 0; `pointLightIncidence` skips a dark light, so it costs no
  shadow rays: half the scene's at night) and the sky is that of the sun at the horizon, dimmed by e per degree (about
  as twilight's illuminance falls; dark by nautical twilight), its model shared. A physical twilight needs another
  model (Wilkie et al. 2021's Prague sky model goes down to -4.2 degrees).
- Checks: the Cornell box, Lighting and Showcase byte-identical with the same counters; Clear Sky 0.18 to 0.20 s for
  the preview (Outdoors 0.20 s); a sky is built in 1 to 4 ms. At a low sun the sky turns orange, the disc shows in the
  background, and mirrors reflect the circumsolar glow around it; at 17:30 the warm sun comes low from the west, at
  -2 degrees the scene is dark but for the sky's afterglow, at -7 black but for the scene's ambient light.

## Open question: brightness of images

- Brightness of images: a plain factor, or normalized as the lights' is (1 lights a white surface facing up to white)?
  HDR files come in arbitrary scales, which speaks for the normalized one; a plain factor keeps an LDR image looking as
  it is. Perhaps a factor with a readout of the light it gives.

### Resolution

The user's decision (2026-12-09): a plain factor with a readout. The explorer shows how bright the environment lights a
white surface facing up, without shadows, in the lights' units (part 1's resolution).

## 4. A sun in an image

- The noise check of the HDR images (`DONE/illumination-environment-light.md`, part 2): in the Outdoors scene, the
  sun of its image is 4 to 10 times as noisy as a directional light of its size and light (undenoised previews; twice
  as noisy denoised), the means the same. Cause: the sampler picks the sun's cells by their share of the whole sphere's
  luminance (about half there), so how many of the 16 shadow rays reach the sun depends on the sample sequence, and
  its light with it; the directional light's ratio estimator is exact (the lit fraction times its irradiance). About
  half of the rays also go below a floor's horizon (the image's ground), where they light nothing.
- Candidates:
    - The sun found in the image (compact cells far brighter than the rest) and sampled apart: a fixed share of the
      rays to it, the others to the remaining cells (stratified by the two parts: each direction's density stays one
      function, so `environmentWeight` and the rays that find the background keep working), its part lit by the lit
      fraction times its irradiance, as a directional light is.
    - Or the sun taken out of the image into a directional light that shows its disc, as the physical sky's sun is
      (done part 3), its cells left as the sky around it.
- Measure against the Outdoors scene with the sky without its disc and a directional light (the table in the done
  file).

### Resolution

The first candidate, in the sampler and the light alone (no scene model, no change to the image):

- `EnvironmentSampler` keeps peaks apart: the cells brighter than 256 times the mean cell and the cells beside them
  brighter than 4 times it (the sun's edges: left in the rest, a sample found a corner of the sun in a dim cell and
  took it far too bright; the sunlit ground's noise 1.50 with them there, 0.79 without), up to 64, where they hold a
  sixteenth of the light or more and not all of it. `samplePeaks` and `sampleRest` sample each part by its own
  brightness; `density` and `sample` stay the distribution over all cells, so `environmentWeight` and the rays that
  find the background (`Raytracer`) are unchanged.
- `SceneShader::sampleEnvironmentLight` gives the peaks their share of the hit's samples (at least one, the hit at
  least two) and the rest the others, each by the density of all cells per the rest's share. The peaks light by
  their irradiance (`peakIrradiance`: each cell's mean luminance by the cosine at the middle of its light) times the
  share of their samples' light that arrives, each sample weighed by its light per density at its cell's cosine: a
  ratio estimator, as the area lights', so an open surface takes the sun's light whatever the samples, as a
  directional light's. The highlight alike, the multiple importance weights against the diffuse and glossy rays in
  the numerators.
- By the samples' own cosines in place of their cells', the estimate broke at the sun's terminator: the few dim
  samples above the horizon stood for all of the cells' irradiance.

The noise check of part 2 again (previews of the Outdoors scene at 512 x 512, seeds 0 to 3, the root of the per-pixel
variance in 8-bit values; the crops are this check's own, the directional light's numbers part 2's):

| Crop          | Raw before | Raw now | Directional raw | Denoised before | Denoised now | Full before | Full now |
|---------------|------------|---------|-----------------|-----------------|--------------|-------------|----------|
| whole image   | 6.35       | 1.76    | 1.49            | 0.94            | 0.56         | 1.76        | 1.31     |
| chalk sphere  | 5.37       | 0.56    | 1.76            | 1.01            | 0.39         | 1.33        | 0.78     |
| gold sphere   | 6.25       | 3.69    | 4.41            | 1.40            | 1.56         | 1.78        | 1.48     |
| shadows       | 5.33       | 4.04    | 4.03            | 1.40            | 1.03         | 1.41        | 1.21     |
| sunlit ground | 7.07       | 0.79    | 0.46            | 0.69            | 0.33         | 2.00        | 1.38     |

The means agree within 0.2 % (the whole image 174.61 and 175.00 undenoised, 173.99 and 174.02 in full renders). The
gold sphere's denoised noise is a single bright pixel of one seed (part 5). Not measured: the map of
4096 x 2048 (its generator isn't in the repository).

Costs in the Outdoors scene: 9 % more shadow rays (3175843 to 3448610: the second sample at the hits of diffuse
rays), 6 % more CPU time in previews and 9 % in full renders (paired runs against the state before, one pinned
thread each, 6 and 4 rounds). Environments without peaks render byte-identical with the same counters (Shading,
Clear Sky, and the Cornell box, Lighting and Showcase); their paired CPU times within 1 %. No sampling profile was
taken.

Tests: `EnvironmentSampler_test` (`aSunIsKeptApartAsPeaks`, `thePeaksIrradianceIsTheirLightByTheCosine`),
`SceneShader_test` (`aSmallSunInTheEnvironmentLightsWithoutNoise`: a sun of one texel lights a floor to the cells'
irradiance within 2 % with 2, 4, 16 and 4096 samples); all six test DLLs pass in `release` and `high-precision`.

## 5. What the sun in an image left

Found while the sun's cells were taken apart (`DONE/illumination-environment-light.md`, part 4):

- A sun at a pole of the sampler's grid isn't found. The grid's rows have equal heights, so the top row reaches 5
  degrees from the zenith at 256 columns (2.5 at 1024), and a cell's directions (at least 4 x 2, one per texel of its
  width) lie 2.5 and 4.4 degrees from it: a sun of 0.1 degrees straight above in a 1024 x 512 map gets no weight, no
  samples and no light (a floor took 0.0031 of 1.0031; a sun of 5.7 degrees there lights as it should). Directions
  per texel of the cell's height too, or the pole's cells by their texels.
- The sunlit ground keeps 1.7 times the noise of a directional light's (0.79 against 0.46 of 255, undenoised
  previews): the samples of the rest go below a floor's horizon by half, as before.
- Single bright pixels on the brushed gold sphere's rim, from the sky's samples in its highlight at grazing angles
  (as before; one of 4.5 beside 0.4), which the denoiser now spreads into a glow instead of dropping
  (`DONE/illumination-dispersion-refraction.md`, the excess layer).

### Resolution

The sampler's grid and the weights of the cells at the sun's edge, in `EnvironmentSampler` alone:

- The grid is rings of equal height in place of rows of as many cells each: a hemisphere's k-th ring from its pole
  lies between the heights 1 - (k / n)^2 and 1 - ((k + 1) / n)^2 and has 8 k + 4 cells of equal azimuth, 4 at the
  pole (n rings per hemisphere, a quarter of the columns before: as many cells, 8 n^2, of the same solid angle). No
  wedges at the poles: a sun straight above or below lies in a few small cells, which are its peaks. A ring by a
  sample's one coordinate and a cell of it by the other, as the rows and columns before, so a hit's samples spread
  evenly over the heights and the azimuths. A direction's cell by its azimuth and by 1 - |y| from its other two
  components (near a pole y has no digits left for it).
- First tried: the squares of an equal-area map of each hemisphere (the octahedral map's halves, Clarberg 2008).
  Its cells are compact too, but a row of them crosses all heights: the Clear Sky scene's ground had 0.67 of noise
  for 0.47, its chalk sphere 0.76 for 0.54 (the Shading scene's 2.57 for 2.29). With the rings 0.48, 0.56 and 2.30.
- The peaks and the cells beside them take their weights and lights from 16 x 16 directions in place of the cell's
  own few (one per texel), and a cell beside a peak is a peak by that mean. A corner of the sun in a cell whose own
  directions missed it stayed in the rest, where a sample found it rarely and took it far too bright: 12 to 30
  specks per undenoised preview of the Outdoors scene (pixels above 3 times white outside the gold sphere's
  highlight, up to 90 times; seeds 0 to 11), now none. These were the bright pixels on the gold sphere's rim too
  (not its highlight's sky samples, as the point above has it), and most of the sunlit ground's noise.

The Outdoors scene again (as part 4's table; before: part 4's state):

| Crop          | Raw before | Raw now | Denoised before | Denoised now | Full before | Full now |
|---------------|------------|---------|-----------------|--------------|-------------|----------|
| whole image   | 1.76       | 1.63    | 0.56            | 0.42         | 1.31        | 0.47     |
| chalk sphere  | 0.56       | 0.42    | 0.39            | 0.29         | 0.78        | 0.23     |
| gold sphere   | 3.69       | 3.49    | 1.56            | 0.77         | 1.48        | 0.98     |
| shadows       | 4.04       | 3.80    | 1.03            | 1.01         | 1.21        | 1.08     |
| sunlit ground | 0.79       | 0.48    | 0.33            | 0.32         | 1.38        | 0.29     |

The sunlit ground is at the directional light's 0.46. The means against renders of 49 samples per pixel by the one
distribution over all cells (part 4's state before the peaks, two seeds; scene-linear luminance): the sunlit ground
0.4716, with part 4's peaks 0.4706 (-0.2 %: the corners the peaks' lights left out), now 0.4713; the chalk sphere
0.5986, 0.5976 and 0.5985. The Shading and Clear Sky scenes' noise is what it was (whole images 3.28 and 1.76 both
ways, their grounds 5.02 and 5.03, 0.47 and 0.48); their images aren't byte-identical any more (other cells, the same
distribution), the Cornell box, Lighting and Showcase are.

Costs: the same rays (Outdoors' shadow rays 3448610 to 3449940, Shading's 4615675 to 4608470, Clear Sky's 6228826 to
6228986). The sampler's calls take what they took (a test of its own, the best of 7 rounds, twice: 8 samples of the
rest 184 to 206 ns for 192 to 230 at 256 columns, 397 to 426 for 413 to 470 at 2048; the densities of 8 directions
15 to 16 ns for 13 to 14, and 28 to 34 for 25 to 31: a square root and a division more). Paired runs (one pinned
thread each, 16 rounds, against a build of the same tree with the sampler as it was; the machine a third busy with
other work, so each beside 16 rounds of that build against itself): the Outdoors scene's previews +0.9 % (the build
against itself +0.1 %), the Shading scene's +2.6 % (+1.4 %); shorter runs before scattered more (Outdoors' previews
+1.0 and +3.8 %, its full renders -0.3 and +6.5 %, Clear Sky +1.4 to +3.9 %, the Cornell box, without an
environment, +0.4 %). About 1 % then, within what these runs resolve. No sampling profile was taken.

Tests: `EnvironmentSampler_test` (`aSunAtAPoleIsKeptApartToo`: a sun straight above and straight below is half the
light in its peaks, sampled there, with its light on a surface facing it; part 4's tests now with a sun whose
radiance falls off evenly towards its edge), `SceneShader_test` (`aSmallSunStraightAboveLightsToo`: the top row of a
latitude-longitude map lights a floor to 1 within 5 % with 2, 16 and 4096 samples, and the explorer's irradiance
shows it); all six test DLLs pass in `release` and `high-precision` (5430 tests each).

## 6. The background's light through glass

Found while the Interior scene's glass front was measured for the portals:

- A sky seen through a clear pane lights what lies behind it too bright. A diffuse or glossy ray that finds the
  background shares its light with the shadow rays of the hit it left (`environmentWeight`), but a ray that a
  transmissive surface sent on found it whole, and the hit's shadow rays, which pass such surfaces straight, took
  the same light. A ground with a chalk sphere under a sky, with and without a pane of a dielectric with the index 1
  above them (previews, the image's mean luminance): 0.07724 and 0.09034 under a twilight sky, 17 % more; 0.45898
  and 0.47829 with the sun up, 4 % more (the sun's disc, a directional light's, was found again too).

### Resolution

- `Raytrace::backgroundShare` points to a `BackgroundShare` of the hit that a diffuse or glossy ray left: the
  environment, the number of its shadow rays there (none where the hit takes none: seen from inside its object, a
  lobe that doesn't reflect), the number of the rays, the ray's direction and its density among them. Refractions
  carry it on (the mirror, the rough and the dispersed ones), reflections don't.
- `Raytracer::trace` weighs the background of a ray that misses everything by `BackgroundShare::weight()`, 1 less
  the shadow rays' weight by the power heuristic, in place of the weights that `traceGlossyReflection` and the
  diffuse rays applied to their own misses, and leaves the discs of directional lights to the shadow rays for such
  rays too.
- The panes then: 0.07724 and 0.07726, 0.45898 and 0.45895. The Cornell box, Lighting and Showcase render
  byte-identical with the same counters; Outdoors and Clear Sky, with their glass objects, 0.07 % and 0.12 % darker.
- The emitters of area lights behind glass had the same fault: `DONE/rendering-emitters-behind-glass.md`, where
  the share became `Raytrace::lightShare`, a `LightShare`, its weight `backgroundWeight()`.

Tests: `Raytracer_test` (`aClearPaneKeepsAnEnvironmentsLight`: a wall under a white environment with and without
the pane, with 16 diffuse rays and by the shadow rays alone, within 2 % of each other;
`aClearPaneKeepsADirectionalLightsDiscFromTheDiffuseRays`).

## 7. Portals

- Rectangles in windows and doors (position, rotation, size) that tell the shadow rays where the environment comes in.
  They are invisible and change only the noise, never the mean.
- First version: sample the portal's visible polygon (`BoxLightFaces` clips a rectangle at the horizon) and combine it
  with the sampler's directions by multiple importance sampling, so that a missing or misplaced portal stays correct.
- `environmentWeight` and the rays that find the background (`Raytracer`) need the combined density.

### Resolution

- `EnvironmentPortal` (a rectangle by its middle, its edges' directions and half sizes, one-sided: it counts for the
  points its normal points to), `EnvironmentPortals` (the scene's, component-wise in lanes, at most 32,
  `SceneShader::setEnvironmentPortals`) and `PortalView`, the portals as a hit sees them. Not the visible polygon by
  `BoxLightFaces`: the rectified coordinates of Bitterli, Novak and Jarosz, in which a portal is a rectangle from any
  point (in its frame at the hit, a direction (x, y, 1) / d has alpha = atan x and beta = atan y), so that the
  authors' table per portal can follow on the same samples. The view keeps the rectangle around each portal's part
  above the hit's horizon, picks a portal by its rectangle's area and a direction evenly in it (close to even in
  solid angle: a density of d^3 / ((1 + x^2) (1 + y^2)) per solid angle, 1 straight ahead), 8 portals and 8 samples
  at a time.
- `SceneShader::sampleEnvironmentLight`: a hit in front of a portal sends half of the samples that aren't the
  peaks' through the portals (`EnvironmentPortals::sampleShare`; the number rounded up or down by a hash of the
  hit's seed), the others by the environment's brightness. One strategy: every sample of both parts is weighed by
  the density of the mixture (half the portals' plus half the environment's, `EnvironmentSampler::restDensity`),
  and so are the diffuse and glossy rays that find the background (`BackgroundShare::weight`, part 6). A portal
  missing, misplaced or in the open leaves the light as it is; scenes without portals take the samples and the
  arithmetic they took (the Cornell box, Lighting, Showcase, Shading, Outdoors and Clear Sky byte-identical to
  part 6's, with the same counters).
- The portals' samples have a sample sequence of their own, and each part's indices run in a row over the pixel's
  sub-samples. As halves of one sequence, each half's points weren't stratified: a wall behind a window, 4 x 4
  sub-samples of 16 samples, had 1.8 % of noise between seeds for 0.9 % (5.4 % without the portal).
- The share is half. Three quarters measured in the Interior scene (the sky's light alone, undenoised, two seeds):
  the room's regions little better, its forest, whose hits lie in front of the portals too, 23.4 % of noise for
  19.8 % and the whole image 47 % for 38 %.
- Scene model: `PortalModel` (name, position, rotation in degrees as an object's, width and height; unturned in the
  xy plane, facing +z, the room's side), `BackgroundModel::portals` for an image or a sky, `"portals"` in scene
  files beside `"environment"` or `"sky"` (an error beside `"color"`; the position and a size above 0 required), the
  schema, `SceneCompiler::setBackground` (a warning beyond 32), the explorer's *Portals* rows (name, position,
  rotation, size, *Remove*, *Add portal* at the camera's look-at point). The Interior scene has two: the glass of
  its left wall and of the back wall's left part (`tools/make_interior_scene.py`).

Measured (`Raytracer_test`'s scenes, 32 seeds, a pixel's mean and its deviation between the seeds):

| Scene                                             | Without       | With the portal |
|---------------------------------------------------|---------------|-----------------|
| A wall behind a window (0.2398), 16 shadow rays   | 0.2365, 0.177 | 0.2355, 0.0186  |
| the same, 2 x 2 sub-samples                       | 0.2477, 0.042 | 0.2393, 0.0084  |
| the same, 4 x 4 sub-samples                       | 0.2394, 0.013 | 0.2399, 0.0022  |
| the same, 4 x 4 sub-samples of 64 shadow rays     | -, 0.0053     | -, 0.0004       |
| A floor under a white sky (1), a portal above it  | 0.9984, 0.006 | 0.9983, 0.045   |
| the same with 16 diffuse rays                     | 1.0003, 0.003 | 1.0022, 0.008   |

The Interior scene, previews of 512 x 512, two seeds, the noise of a region (the root mean square of the pixels'
differences per the root of 2, per the region's mean):

| Region        | The sky's light alone, undenoised | The whole scene, denoised |
|---------------|-----------------------------------|---------------------------|
| right wall    | 299 % to 130 %                    | unchanged                 |
| floor right   | 190 % to 80 %                     | 21.2 % to 16.5 %          |
| wood volume   | 165 % to 93 %                     | 13.7 % to 10.2 %          |
| sofa left     | 162 % to 132 %                    | 16.9 % to 16.4 %          |
| table top     | 168 % to 158 %                    | unchanged                 |
| floor front   | 102 % to 100 %                    | unchanged                 |
| ceiling       | 303 % to 297 % (no direct sky)    | unchanged                 |
| forest left   | 17.8 % to 19.8 %                  | 10.5 %, unchanged         |

- The sky's light alone (`--denoise=0 --diffuse-samples=0`, the scene's lights removed): the regions' means the same
  with and without the portals (the whole image 0.2303 and 0.2302). Unclamped and without the irradiance cache
  (`--glossy-clamp=0 --irradiance-caching=0`) the whole scene's regions too.
- In the default preview, the regions lit through the glass get brighter with the portals (floor right 0.0294 to
  0.0335, wood volume 0.0261 to 0.0295): the firefly clamp takes less of the sky's light where more rays share it
  (the sky's light alone on the floor right: 0.0075 without, 0.0115 with the portals, 0.0134 unclamped). The forest
  0.9109 to 0.9019, the whole image 0.4817 to 0.4806.
- The gain indoors is bounded by what lies outside: a ray through the glass ends at a fir or the ground as often as
  not, which the brightness seen through a portal wouldn't know either.
- The whole image's noise between two seeds (the luminance compressed as l / (1 + l)): 39.4 % to 38.4 % undenoised,
  16.2 % to 16.0 % denoised: the forest, the lamps and the fire make most of it.
- Costs, the Interior's preview: 51.87 M to 53.36 M shadow rays, 62.4 M to 64.5 M object tests of them, 553 M to
  665 M node visits (the rays through the glass traverse the forest), the secondary rays and the 10064 irradiance
  records the same; 3.3 s to 3.7 s (76 s to 83 s CPU), the full render 57 s to 68 s.

Performance review, paired runs (both builds at once, one thread each on a P-core of its own, swapped every round,
the ratios of the traces' CPU times), the state before part 6 against this one:

| Scene                        | Rounds | Mean ratio |
|------------------------------|--------|------------|
| Cornell box                  | 6      | 1.005      |
| Lighting                     | 6      | 0.995      |
| Showcase                     | 6      | 0.984      |
| Outdoors                     | 6      | 0.991      |
| Clear Sky                    | 18     | 1.013      |
| Shading                      | 12     | 0.997      |
| Interior without its portals | 4      | 0.999      |

Single rounds scatter by 5 to 10 % (Clear Sky's short preview by more): no cost that these runs resolve for scenes
without portals. The Interior with its portals against without them, in this state: 1.127 in previews (4 rounds),
1.139 in full renders (2 rounds). That is what the portals' rays cost there: they pass the glass and are tested
against the forest. No sampling profile was taken.

All six test DLLs pass in `release`, `high-precision` and `clang-release`.

## Tests (done parts)

- Rotation: the rotated environment gives what the unrotated one gives in a scene turned the other way (radiance,
  irradiance, density); the defaults leave the Shading scene's image and counters as they are.
- HDR: a small sun in an image lights a surface as a directional light of the same irradiance and size does, by the
  irradiance and by the shadow's penumbra.
- Sky: radiances against the authors' reference code ported to Python (4 skies, 5 directions, 4 wavelengths within
  0.2 %; near the sun within 0.5 %), the solar radiance at the disc's center, the sun's irradiance against an integral
  over its disc and the sky's on a surface facing up against a numeric integral (`HosekWilkieSky_test`); the
  illuminance per 100000 lux against the Python port (within 3 %), the sun off and the sky dimmed below the horizon,
  the sampler's share of the light against the model's integral, the azimuth turning the sky, the sun's spectrum and
  its disc against its directional light (radiance times solid angle, `SkyShader_test`); mirrors leave a disc's
  highlight to the disc (`SceneShader_test`); the sun's position against the Almanac, the equation of time, the
  seasons and the polar night, a planet turning against its orbit (`sun_position_test`); the compiler's sun after the
  lights where the place and the time put it, in place when north turns, off at midnight, gone with the sky
  (`SceneCompiler_test`).
- Portals: the mean of many seeds with and without them is the same, inside and outside the room, the variance lower
  (inside; outside it is higher). `PortalView_test` (the density of all directions is 1, the samples pass the portal
  with their densities and give its form factor against `BoxLightFaces`, tilted and for two portals, a point behind
  a portal or facing away sees none, portals beyond the first block count), `EnvironmentSampler_test`
  (`theRestsDensityLeavesThePeaksOut`), `Raytracer_test`
  (`aPortalKeepsAnEnvironmentsLight`: a floor under a white environment with a portal in the open, 16 seeds, within
  4 % by shadow rays alone and 1.5 % with diffuse rays; `aPortalLowersTheNoiseBehindAWindow`: the window's form
  factor within 1.5 % and a third of the deviation or less), `PortalModel_test`, `BackgroundModel_test`,
  `scene_json_test` (`readsAndWritesASkysPortals`, the errors), `scene_schema_test`, `SceneCompiler_test`
  (`aBackgroundsPortalsBecomeTheScenes`), `SceneExplorer_test` (`editsABackgroundsPortalsThroughItsWidgets`).

## 8. Portals by the brightness, rooms, and Light mode

(from the open item's part 1 and its test)

- Then Bitterli, Novak and Jarosz 2015, "Portal-Masked Environment Map Sampling"
  (https://cs.dartmouth.edu/~wjarosz/publications/bitterli15portal.html): the environment re-parametrized per portal, so
  that the part seen through it is an axis-aligned rectangle of one summed-area table; samples follow the brightness
  within the window.
- A hit outside a room that lies in front of a portal sends half its samples through it too: the Interior scene's
  forest has 19.8 % of noise for 17.8 % (the sky's light alone, undenoised; 10.5 % denoised either way), a floor
  under a white sky with a portal above it 4.5 % for 0.6 %. A portal's depth (the room behind it as a box), or the
  share by the portals' part of the hit's hemisphere, would spare them.
- The explorer lists the portals; Light mode's overlay doesn't outline them, and they can't be picked or dragged.
- Test: a sun seen through a window lights the room as without the portal, and with less noise than by even
  directions through it.

### Resolution

- Tables (`EnvironmentPortals`, the paper's sections 2 and 3): per portal frame (portals of the same axes share
  one) the environment's brightness times the solid angle per alpha and beta, (1 + x^2) (1 + y^2) / d^3, in 256 x
  256 cells over the half-space behind the portal, as a summed-area table (summed in double, kept per its whole).
  The brightness is the one the environment's other samples follow, `EnvironmentLight::restDensity`: without the
  sampler's peaks, whose cells a portal's sample counts nothing in (a sun in an image keeps its own samples, a
  sky's sun is a directional light). `SceneShader` builds them where the portals or the background are set
  (`buildEnvironmentPortals`; 1.3 ms for the Interior's two tables; the compiler clears the portals before a new
  background, so they are built once).
- A cell is the mean of 2 x 2 points. By its middle alone, a cell that a bright part's edge runs through counted
  as dim, and the samples that found the part there many times their share: the estimate of a sky with a patch of
  400 times the rest came out 1.8 % low at 16384 samples and reached its value only at 4 million.
- `PortalView` with tables: a portal by the brightness in its rectangle (four bilinear lookups: the sum over the
  cells' parts), alpha by the rectangle's columns (a bisection over the columns between its bounds, ended once
  every lane has its column, then linear in it), beta by the brightness along that column, 8 samples at a time,
  the lookups gathers. The density per solid angle is the cell's brightness per the rectangles' sum times d^3 /
  ((1 + x^2) (1 + y^2)), summed over the portals a direction passes; directions that pass none skip the table by a
  branch (two arc tangents and four lookups). A portal that shows no brightness counts nothing. Portals built
  without a brightness keep the even directions (the earlier tests).
- Rooms: a hit behind any portal's plane counts no portal. The fronts of a room's portals bound it (windows in
  several walls); what lies in front of one wall's plane but beside the room no longer samples through a window
  it sees from outside. No model data and no rays for it. It doesn't cover a floor in the open under a single
  portal (in front of it: the user's to place), and hits of rooms that aren't in front of all the scene's
  portals (two buildings) take their samples by the environment alone, as without portals: no error, no gain.
- Light mode (`SelectionKind::Portal`): the overlay outlines the portals of an image or a sky (a hovered or
  selected one with a line to the side it faces), the picker takes the first rectangle the cursor's ray passes
  through where it points at no light (`ScreenProjection::rayThrough`, `portalCrossing`), a right-drag moves the
  selected portal along z, the explorer's portal nodes select by a click and open for a pick, *Duplicate* and
  *Delete* take a portal (the layout stays: no light or object is numbered anew), the Metrics panel shows its
  size, middle and facing.

Measured:

| Case                                                              | Before        | Now             |
|-------------------------------------------------------------------|---------------|-----------------|
| A bright part behind a window (`Raytracer_test`), mean, deviation | 0.583, 0.0222 (no portal) | 0.592, 0.0074 |
| Two portals, a sky with a patch (`PortalView_test`), a sample's deviation | 3.43 (even directions) | 0.30 |
| the same, the irradiance at 262144 samples                        | 1.2007        | 1.1990          |

The Interior scene, the sky's light alone (`--denoise=0 --diffuse-samples=0`, the scene's lights removed), previews
of 512 x 512, six seeds, a pixel's deviation between the seeds per the region's mean:

| Region      | Before | Now  | Now with even directions |
|-------------|--------|------|--------------------------|
| floor       | 70 %   | 76 % | 70 %                     |
| boards      | 90 %   | 89 % | 93 %                     |
| right wall  | 236 %  | 237 %| 240 %                    |
| sofa        | 151 %  | 153 %| 151 %                    |
| table       | 87 %   | 84 % | 87 %                     |
| ceiling     | 202 %  | 200 %| 200 %                    |
| forest      | 16 %   | 15 % | 15 %                     |
| whole image | 38 %   | 34 % | 34 %                     |

- The forest's and the image's gain is the rooms' rule. Inside the room the tables gain nothing over even
  directions, as the open item expected: firs hide the sky behind the glass, and the brightness seen through a
  portal doesn't know them. Tables with an even part mixed in (a quarter, a half) lay between the two. The means
  are the same (the whole image 0.2302 and 0.2304).
- The whole scene's denoised preview, six seeds: the regions' noise unchanged (the image 25 % both ways).
- Costs, the Interior: its preview 1.028 of the CPU time before (six alternating rounds; 1.045 before the
  bisections ended early and the densities skipped the table), 50.73 M to 50.80 M shadow rays, the full render
  52.3 s to 54.5 s (one run). That is the tables' lookups per hit, for no gain in this scene. No sampling profile
  was taken.
- Scenes without portals don't run the changed code: the Cornell box, Lighting, Showcase, Outdoors, Clear Sky and
  Shading byte-identical with the same counters.
- In single precision a rectangle's sum is good to about 1e-7 of its table's whole, so a portal that shows less
  than 1e-5 of its half-space's brightness is a few percent off in its density.

All six test DLLs pass in `release`, `high-precision` and `clang-release`.

## 9. The noted questions: the ambient light by the background, a colour as a light with a sun

(the open item's last two questions)

- The ambient light (the stand-in for the further bounces) stays a value of its own; it could follow the environment's
  mean radiance.
- A colour background with a directional light's properties (the user's idea, 2026-12-09): a direction, an angular size
  and a brightness in the lights' units, a sun with the colour as the sky around it, or the colour lighting as an
  environment light (shadow rays, weighed against the diffuse and glossy rays, the explorer's readout). Noted only: a
  real sky box gets complicated fast (the user).

### Resolution

All three are settings that are off by default, so scenes without them render as before.

- The ambient light follows the background (`AmbientLightModel::backgroundShare`, `"ambient": {"backgroundShare": x}` in
  scene files, the explorer's *From background* and *Share*): the background's radiance averaged over all directions
  times the share, in place of a colour and a brightness. `EnvironmentLight::meanRGB()` gives an image's and a sky's
  mean, a sky's with its sun; a colour background gives its own colour, a lamp's or a measured emission its spectrum.
  The compiler sets the background first and the ambient light anew wherever the background changes. A share of 1 is
  the light as if nothing hid the background: outdoors about right, a room needs less.
- A colour lights as an environment light (`BackgroundModel::environmentLight`, `"environmentLight": true` beside
  `"color"`, the explorer's *Environment light* with its readout): `ColorEnvironmentShader` wraps the colour's own
  shader (what rays see stays the same bit for bit) and gives it an even `EnvironmentSampler`, one for all colours. It
  takes portals as an image and a sky do.
- A sun of the scene's own: a directional light, which has the direction, the angular radius, the colour and the
  brightness in the lights' units already, may show its disc in the background (`LightModel::showsDisc`,
  `"showsDisc": true`, the explorer's *Shows its disc*, with an angular radius above 0). `LightInfo::showsDisc` was
  there for a sky's sun. So the background gets no direction and no size of its own: a colour with such a light beside
  it is the sun with the colour as the sky around it, and there may be several.

What it brings and costs (previews of 512 x 512, two seeds, the noise of the 8-bit values):

- In the open (three balls on a plane under a blue colour): the colour as a light also lights what the diffuse rays
  hit, so the balls' undersides are no longer black; the noise stays (1.96 for 2.05 undenoised, 0.60 for 0.54
  denoised). It takes 4.4 s of CPU time for 2.6 s (medians of five). The even sampler sends about half of its
  shadow rays below the hit's horizon.
- In a room with one window: 1.28 of noise with a portal for 4.03 as a plain colour (3.77 for 6.86 undenoised), for
  7.6 s of CPU time to 3.2 s (5.9 s without a portal). Without a portal it is worse than the plain colour (6.27,
  13.90) and little more than half as bright as it should be: the shadow rays that find the window are few and bright,
  and `glossyClamp` limits the diffuse rays that bring them. With the clamp and the irradiance records off, the room
  is as bright with a portal as without (0.0915 both, the mean of the linear green). The same goes for an image or
  a sky behind a window: rooms want portals.

The nine scenes rendered before and after (the three check scenes, Forms, Materials, Scattering, Form Lights, Mesh
Lights, Outdoors) are byte-identical, with the same ray counters, and take the same time within the noise (one pinned
thread each, 8 paired rounds: Cornell box 1.012 +- 0.012, Studio 0.995 +- 0.010).

All six test DLLs pass in `release`, `high-precision` and `clang-release`.

Tests: `EnvironmentSampler_test` (`itsMeanLuminanceIsThatOverAllDirections`), `EnvironmentShader_test`
(`itsMeanIsTheRadianceOverAllDirections`), `SkyShader_test` (`itsMeanIsTheRadianceOfTheSkyAndTheSunOverAllDirections`:
against the shown radiance over 2048 directions and against the light on surfaces facing all ways),
`ColorEnvironmentShader_test`, `Raytracer_test` (`aColourLightsAsAnEnvironment`: a wall by shadow rays alone, by diffuse
rays alone and by both), `BackgroundModel_test`, `LightModel_test`, `light_compilation_test`, `SceneCompiler_test`
(`aColourLightsAsAnEnvironmentWhereItSaysSo`, `theAmbientLightFollowsTheBackground`), `scene_json_test`,
`scene_schema_test`, `SceneExplorer_test` (`editsAColourBackgroundsLightAndItsSun`).

## Commits

- `30d2cf4` feat: the environment turns, brightens, takes HDR images, and a physical sky with its sun lights the scene
  (all three parts: they share the background's model, compiler and explorer rows)
- `af7ff86c` feat: a sun in an environment image is sampled apart: the sampler keeps the few cells that hold it (and
  their edges) as peaks, a hit gives them their share of its shadow rays and lights by their irradiance times the lit
  fraction of their samples, as a directional light (EnvironmentSampler::samplePeaks, sampleRest, peakIrradiance;
  SceneShader::sampleEnvironmentLight); the density of a direction stays that of all cells. The Outdoors scene's sunlit
  ground 7.07 to 0.79 of noise in previews, 9 % more shadow rays; environments without peaks render byte-identical
- `96da0f23` fix: a sun at the environment sampler's pole lights, and its edge cells leave no specks: the sampler's
  cells are rings of equal height around the vertical (equal solid angles, 4 at the pole) in place of rows of as many
  cells; the peaks and the cells beside them take their weights and lights from 16 x 16 directions. The Outdoors
  scene's sunlit ground 0.79 to 0.48 of noise in previews, 1.38 to 0.29 in full renders
- `a65d885d` feat: portals for the environment light: rectangles in a room's windows and doors (EnvironmentPortal,
  EnvironmentPortals, SceneShader::setEnvironmentPortals, at most 32, one-sided) through which a hit in front of them
  sends half of the environment's shadow rays that aren't its peaks', evenly in Bitterli, Novak and Jarosz's rectified
  coordinates (PortalView: the rectangle around each portal's part above the hit's horizon, 8 portals and 8 samples at a
  time), on a sample sequence of their own. Every sample and the diffuse and glossy rays that find the background are
  weighed by the density of the mixture, so the light stays what it is with a portal missing, misplaced or in the open.
  The sky's light through glass is counted once: a diffuse or glossy ray's share of the background stays with the rays
  that carry it on through transmissive surfaces (Raytrace::backgroundShare, BackgroundShare; a sky through a clear pane
  lit the floor under it 17 % too bright, Outdoors and Clear Sky are 0.1 % darker). Scene model: PortalModel,
  BackgroundModel::portals, "portals" beside an image or a sky in scene files and the schema,
  SceneCompiler::setBackground, the explorer's Portals rows. The Interior scene has two, its screenshot rendered anew:
  the floor by its glass 21 % to 16.5 % of noise in the denoised preview for 13 % more CPU time (the portals' rays pass
  the glass into the forest); a wall behind a window 74 % to 7.8 % with 16 shadow rays. Scenes without portals
  byte-identical (the Cornell box, Lighting, Showcase, with the same counters) and within 0.98 to 1.03 of the CPU time
  in paired runs
- `d58c2094` feat: portals follow the brightness seen through them (Bitterli, Novak and Jarosz 2015): a table of the
  environment's brightness per portal frame, portals and directions picked by it (EnvironmentPortals, PortalView); a
  hit behind any portal's plane counts none; Light mode outlines, picks and drags the portals
- `b8139d10` feat: a colour background lights the scene as an environment light, directional lights show their disc as a
  sun, and the ambient light follows the background (part 9)
- `22ccddc2` docs: a guide to reducing noise in the README, with part 9's room as its measurements

## Related backlog items

- `DONE/illumination-light-types.md`: the environment light and its sampler
- `DONE/rendering-texture-minification.md`: filtered lookups, also for environment images
- `illumination-polarized-spectral.md`: the polarized sky, an extension of the physical sky (part 3)
