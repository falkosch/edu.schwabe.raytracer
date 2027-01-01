# Scene Model

Static library: the scene as the user sees and edits it (the UX model), its scene files, and the compiler into the
raytracer's scene (the technical model). Depends on `raytracing` and Boost.JSON (vcpkg). Namespace `scenemodel`.

Keep the two models apart: names, colors as picked, Euler angles, brightness units and notes live here, never in
`LightInfo`, `SceneObject` or the shaders. The model is plain data with `operator==`, so the compiler can diff two
models. Its vectors are `Float3` (positions, scales, angles, color values) and `Float2` (a pyramid's sides, a spot's
outline sizes, barn doors and tilt, a texture's scale and translation, a thermal camera's temperature range), whose `==`
yields a mask per component: the
structs that hold one (`BackgroundModel`, `CameraModel`, `Color`, `FogModel`, `FormModel`, `LightModel`,
`PlacementModel`,
`MaterialModel`, `PortalModel`, `SolidNoiseModel`, `SpotModel`, `SpotOutlineModel`, `SpotBarnDoorsModel`,
`TextureTransformModel`)
compare every member by hand in their
`.cpp` (`allTrue(a == b)` for the vectors), through structured bindings that stop compiling when a member is added,
and each has a test that changes every member. The other structs default it. The scene files' arrays of numbers become
the vectors at the reader's and writer's boundary (`scene_json.cpp`).

## Model (`include/scenemodel/`)

- `SceneModel` -- name, description, `CameraModel`, `BackgroundModel` (a color times its brightness, which lights the
  scene as a light where it says so, `environmentLight`, else by the diffuse and glossy rays that find it alone; or an
  environment image or a sky, which always do, `isEnvironmentLight`: the image's texture, projection, horizon radius,
  rotation in degrees as an object's and brightness, a plain factor of the image's radiance; the sky's place and time on
  the planet, turbidity, ground colour and brightness, an exposure: 1 shows a white surface facing up white under 100000
  lux; `SceneCompiler::environmentLight` tells how bright each lights a white surface facing up, in the lights' units, a
  sky with its sun; a sky may have `stars` and be without `air`, see below; an environment light's `portals`,
  `PortalModel`s: rectangles in a room's windows and doors by
  their middle, rotation in degrees as an object's and width and height, unturned in the xy plane and facing +z, the
  side of the room; they show and block nothing, and more of the background's shadow rays go through them),
  `AmbientLightModel` (a colour and a brightness, or `backgroundShare`: the background's radiance averaged over all
  directions times that factor, `SceneCompiler::ambientLight` its brightness), `FogModel`s, `LightModel`s,
  `ObjectModel`s
- `FogModel` -- air that dims what lies behind it and in which the lights' beams and halos show: a name, the distance
  over which the light falls to 1/e, a colour (the share it scatters: white mist, dark smoke), the anisotropy, a shape
  (everywhere, a box or an ellipsoid by its middle, rotation in degrees and whole sizes, or a `FormModel` by its
  middle, rotation and scale: any solid, `SceneCompiler::fogForm`; a mesh that isn't closed gives none, with a
  warning; all but everywhere with a softness towards their bounds, which a form without bounds ignores), a falloff
  height above a base height (ground mist) and wisps (their strength, size and seed). The compiler
  gives them to `SceneShader::setFog` in place (`SceneCompiler::setFogs`; a measured colour as a colour spectrum,
  `fogSpectra`; the first `raytracer::Fog::MaxVolumes` = 8, with a warning beyond); a change never rebuilds the scene.
  It keeps the fogs' forms while they stay (`fogForms`, a `CompiledFogForm`: the form and, for a soft edge, the table
  of its depths), tells their bounds (`fogInfos`, `fogInfo`: infinite for one without) and gives the glowing objects
  that are no lights to the fog as such (`updateGlows`, `SceneShader::setGlows`: after a rebuild and for the changed
  objects, only while the scene has a fog)
- The sky's sun stands where the planet puts it, not where it is set: the latitude, the day of the year, the local
  mean solar time (the planet's turn, 12 when the mean sun culminates), the planet's axial tilt (0 to 180 degrees,
  the Earth's 23.44) and where north lies in the scene (0 towards -z, 90 towards +x). `sun_position.h`
  (`sunPosition`, a `SunPosition`: the elevation, the azimuth from north towards east and the distance per the orbit's
  mean one) takes the planet's orbit as
  an ellipse (Kepler's equation; the first sun's `OrbitModel`, by default the
  Earth's of 2000, `OrbitModel::earths()`: its period is the year, of any length), the tilt between the orbit
  and the equator, and the turn by the mean sun: noon wanders by the equation of time and the noon sun draws the
  analemma; beyond 90 degrees of tilt the planet turns against its orbit (the mean sun's right ascension runs
  backwards). No refraction. Tests against the Astronomical Almanac's low-precision formula (0.02 degrees; it agrees
  within 0.006), the equation of time's extremes (February 11, November 3), the solstices' noon sun, the polar night
- A sky's stars (`StarsModel`, none by default): their seed, a brightness (the factor of their light under the sky's
  exposure: 1 as faint as beside the day's sky, 1e5 to 1e6 as a camera shows them at night), how much they gather in a
  galaxy's band and how that lies in the sky (its tilt against the equator, the right ascension of its node, its
  middle's angle from there; the Milky Way's by default). Only these are in the model and the scene file: the
  raytracer's `sky::StarField` generates the stars, which the compiler keeps while the seed and the galaxy stay
  (`placedStars`). `starOrientation` turns them by the latitude, north and the `siderealTime` (`sun_position.h`: the
  planet's turn under the stars, 4 minutes a day ahead of the sun). `SceneCompiler::starLight` tells how bright they
  light a white surface. Without `air` (`hasAir()`) a sky is space: what stands in it, or black, all around; no ground;
  its suns and moons light it, the stars only where it says so (`environmentLight`, as a colour), and the heat goes on
  as in a room
- A sky's suns, moons and planets, placed by cause: `BackgroundModel::sun` (a `SunModel`: temperature, radius, a factor
  of its light, 0 for none, and the planet's own orbit as seen from it, without an inclination or a node; the Sun by
  default; `sunPosition` tells where it is, and its light follows its distance: 3.4 % more in January, as much less in
  July), `suns` (further ones, each in an `OrbitModel` around the first: an ellipse by its mean distance in km, period
  in days,
  inclination against the planet's orbit, node, where on it the year begins, eccentricity and where it comes nearest;
  Kepler's equation by `trueAnomaly`, `true_anomaly.h`) and `bodies`
  (`CelestialBodyModel`: what it circles, `OrbitCenter`, orbit, radius, rock or gas, colour, seed and what shapes its
  surface, axial tilt, day, `RingsModel`; the Moon by default). `celestial_places.h` (`celestialPlaces`) tells where
  they stand: their orbits against the plane in which `sunPosition` moves the sun, moons seen from the ground (6371 km
  from the planet's middle), their axes (a moon that shows the planet one side turns at an even pace, so on an ellipse
  it librates), the share of them that the first sun lights and the share in the planet's shadow. `sky_compilation.h`
  (`compileSky`) makes the raytracer's `sky::SkyLight`s and `sky::CelestialBody`s: a sun's light by its temperature and
  size, what lights a body (all suns, and for a moon of the planet earthshine by the Earth's albedo), a sun hidden by
  nearer moons, planets and suns by 256 points of its disc (eclipses; each point by the limb darkening there, at
  560 nm, as the crescent that is left is the disc's darker rim: the share is the light's, not the area's, one for all
  wavelengths, though the crescent's blue is up to a fifth less than that and its red a tenth more), and the shadows on the bodies: `sky::BodyShadow`s
  of the planet, whose air bends red light into it where the sky has air, and of the other bodies, and the nearer suns
  by `sky::uncoveredShare`. A body's own light may be a sky's (moonlight). `compileSuns` gives the suns alone, for the
  heat's course: every half an hour of the last 24. They are the scene's last lights, after the model's
  (`skyLightCount`; `SceneCompiler::skyLights`): another number of them rebuilds the scene, else they change in place
- At night a sky with air glows by itself (`BackgroundModel::airglow`, per the Earth's, 1 by default, none without air):
  about as bright as all its stars, under the sky's exposure as they are. Twilight needs no setting, it follows from
  the sun's place
- A sky's clouds (`BackgroundModel::clouds`, `CloudsModel`s, only with air): a name, the kind (`CloudsModel::of(kind)`
  has a kind's defaults), a seed, the cover (the share of the sky from below), the base's height, the thickness and the
  clouds' size in metres, the distance over which light falls to 1/e in the middle of one, what falls from them
  (`rain`, mm per hour at their base: rain, snow from high bases, ice from cirrus; 0 but for cumulonimbus, 20), and the
  wind's
  speed and where it comes from in degrees (270 west). It carries them on from midnight (`drift`), so another hour shows
  others. `compileClouds` (`clouds_compilation.h`) makes the
  raytracer's `CloudLayerParameters`; the compiler keeps layers by these and their noises by the seed (`cloudLayers`),
  makes a `CloudedSkyShader` where a layer has clouds, and changes them in place. `HeatModel::unitsPerMeter` says how
  large their shadows are in the scene. `SceneCompiler::throughClouds` tells how much of the first sun's light passes on
  average. For the heat (`setHeat`) the raytracer takes the clouds themselves: they shine before the sky, and the suns'
  light of the last day knows where their shadows were
- `HeatModel::pressure` (kPa; none: the Earth's 101.325, or none under a sky without air, `airPressure`): thin air takes
  less heat, a vacuum none. A room in space needs it (the Space Station's scene says 101.325), and walls that are
  insulated (a `temperature` of 20 °C with a `conductance` of 0.3): modelled as thin sheets they lead their heat to
  space. Without air the sky is space's 2.7 K, and the objects' temperatures count from a grey ball's in the suns' light
  (`airTemperature`)
- `CameraModel` -- position, look-at point (level with the horizon: no roll) and vertical field of view; the defaults
  are the start camera the scenes were composed for. `camera_compilation.h` turns it into the raytracer camera's view
  matrix (`compileCamera`) and a view back into a model (`cameraOfView`, at a look-at distance). The UI applies it,
  the compiler doesn't. What sees it: the `sensor` (`raytracer::spectral::Sensor`, the observer by default;
  `sensor_names.h`), the `palette` of one with a single channel (none: its device's, `devicePalette`), `automaticGain`
  and a thermal camera's `temperatureRange` (none: the image's own). The `device` around an image intensifier's or a
  thermal camera's sensor (`DeviceModel`, none: a perfect one) as its data sheet describes it: a tube's signal to noise,
  resolution, halo, exposure time and round window, a thermal camera's pixels and noise; `device_compilation.h`
  (`compileDevice`) turns it into the raytracer's `DeviceLook`, a tube's photons by the light there is
  (`SceneCompiler::whiteIlluminance`) through a goggle's objective (`photocathodeIlluminance`). The UI hands these over
  too. Its `lens` (`LensModel`, none: a pinhole) as a photographer sets it: the f-number (2.8), the focus distance in
  the scene's units (none: the look-at point's), the sensor's width in millimetres (36), the blades (0: round) and
  whether its edge diffracts (yes). `lens_compilation.h` turns it into the raytracer's `ThinLens` by the scene's
  `heat.unitsPerMeter` (`compileLens`; no lens where it has nothing to focus on) and tells the focal length in
  millimetres that the field of view, the sensor and the focus come to (`focalLength`, the explorer's readout): the
  causes are the model's, the focal length and the opening follow. JSON: `camera.lens`, `{}` for the defaults
- `BeyondVisibleModel` (`MaterialModel::beyondVisible`) -- what the sensors see of a material's colour where a picked
  one tells nothing: a level in the near infrared (from 750 nm on) and one in the ultraviolet (below 380 nm), or a
  measured spectrum on the sides that it reaches (the `usgs-*`, `nist-*` and `water-1m` files of `data/spectra` go on to
  1100 nm; one of these as the colour itself goes on by itself). It belongs to one channel (`beyondVisibleChannel()`):
  the diffusion, also an overridden one's (a leaf's image), a metal's F0 or a dielectric's absorption colour (a filter
  black to the eye that lets infrared through). `compileBeyondVisible` (the compiler) makes it a colour spectrum of the
  channel (`ChannelSpectrum::beyond`), a measured metal's own reflectance there (`metalReflectanceBeyond`) without one.
  The observer's image doesn't change by it
- Heat, for the thermal camera alone, in degrees Celsius (`celsius.h` converts to the raytracer's kelvins). The model
  sets causes, the temperatures follow (the raytracer's `SurfaceBalance`): `HeatModel` (`SceneModel::heat`: the air, 20
  by default; an open sky's apparent temperature at the zenith, none: 40 degrees below the air under a physical sky,
  else a room, `SceneCompiler::skyTemperature`; the wind in m/s; `whiteIlluminance`, the lux under which a white surface
  shows as white, none: what a physical sky's exposure says, else 500, `SceneCompiler::whiteIlluminance`: brightness is
  relative, and this tells the light's power; the air's `dailyRange` and `humidity`; `unitsPerMeter`, how large the
  scene is), `TemperatureModel` (`ObjectModel::temperature`, or `MaterialHeatModel::temperature` for the parts that a
  mesh's material or a CSG operand's covers: degrees the object is held at, none: what light and air make of it; a
  `conductance`, with which the degrees are those inside; a pattern, a `ChannelModel` whose red value times `span` is
  added: an image of irregular heat) and `MaterialHeatModel` (`MaterialModel::heat`: the `substance` the material is
  made of, a `Substance` such as concrete, wood or a leaf, its type's by default, with its `thickness` in mm, 0 for
  solid, more than the object is thick for a thin form that stands for a thick wall: `substanceProperties` has each
  one's conductivity, heat capacity, emissivity and usual thickness, by which its heat stays, spreads and gets to its
  other side; the emissivity, the substance's by default, `heatProperties()`; the refraction index of what heat passes;
  what glows its `efficacy`). A physical sky's light warms by its last 24 hours: the compiler gives the raytracer its
  `SkyCourse`
- Lamps (`lamp_heat.h`): `LightModel::efficacy` in lumens per watt, none: that of a lamp of the light's colour
  (`lampEfficacy`: a blackbody's by Planck's law for the 81 % of its power that a filament radiates, 2856 K about 14; gas discharges and LEDs by the share of their power
  that leaves as light, a white LED about 100). What isn't light (`lampHeat`) warms the lamp's glowing object
  (`lampPower`, over its whole surface or the spot's hull, `hullArea`), a filament's four fifths leave as infrared
  (`LightInfo::infrared`), which warms what the light falls on: a candle of 0.3 lm/W lights little and heats much.
  What its fixture keeps of the radiated power warms the lamp too (`fixtureShare`, times
  `LampHeat::radiatedWattsPerLumen`): a gel by a radiometer's reading of the light with and without it (a dyed gel
  passes the near infrared: a blue one takes a fifth of a filament's power), a spot's hull and honeycomb by 2048 rays
  from its emitter through its shutter (a mirror lining sends its share on), a softbox's honeycomb by its slope.
  What is warmer than the air has a plume of rising warm air (`SceneCompiler::setPlumes`, the raytracer's
  `HeatPlumes`: objects held at a temperature by what their surface gives the air, lamps by their body's power, point
  lights by `lampPower` at a point), in still air only (`HeatModel::wind` 0).
  `LightModel::temperature` is the glowing object's where it is given; `CompiledObjectInfo::celsius` tells what it comes
  to. A fog's `dropletSize` (micrometres, 10 by default) tells how much of the heat it takes (`dropletHeatShare`, van de
  Hulst: haze hardly any, dense fog all). All of it changes in place
- `Color` -- a color as picked: its `ColorSpace` (sRGB, linear sRGB, XYZ, xyY, HSV, blackbody, D65, A, a lamp, a narrow
  band, a measured spectrum, a measured emission) and its values there (a narrow band's peak and full width at half
  maximum in nm, 0 for a line), a lamp's `raytracer::spectral::Lamp` in `lamp`, a measured spectrum's or emission's
  table in `spectrum` (`SpectrumTable`: a reflectance or transmittance every step nm from its first, linear between,
  held beyond; an emission a light's spectral power, linear between, 0 beyond; a file of `data/spectra` or
  `data/emissions` by its name, `spectrum_file.h`, values written into the scene, or a parametric spectrum's values
  every nm from 380 to 780 nm, `SpectrumTable::ofShape`, its `SpectrumShape` kept: Gaussian `SpectralBand`s summed, 1
  without bands, times logistic `SpectralEdge`s, a filter's cut-on and cut-off edges, an emitter's bands of at least 2
  nm; shared by copies, compared by content). `color_conversion.h` converts between them (the raytracer's sRGB/XYZ
  matrices; the spectral spaces integrate their spectrum against the CIE 1931 color matching functions, at luminance 1;
  `correlatedColorTemperature` finds the nearest blackbody in CIE 1960 uv, `nearestLamp` the nearest lamp; a colour
  becomes the narrow band of its hue as far from white as the colour, by bisections of the peak per width and of the
  width, or the widest band of its hue where none is that pale: from 550 nm on the spectral locus is nearly straight, so
  a band of an orange or red hue stays saturated). A measured spectrum's colour is the light of D65 it reflects
  (`spectrumXYZ`, every nm: its own luminance, 1 for a reflectance of 1, not luminance 1 as the spectral spaces have); a
  colour picked as a spectrum becomes the reflectance the raytracer would upsample it to (`reflectanceSpectrumOf`, every
  10 nm, one brighter than white its proportions scaled). A measured emission's colour is its own at luminance 1
  (`emissionXYZ`); a colour picked as one becomes its light every 5 nm, its highest value 1 (`emissionSpectrumOf`: a
  spectral space's own spectrum, a lamp's and a band's means over each value's tent, a measured spectrum's D65 through
  it, another colour's D65 through its reflectance spectrum). A light of a lamp or a band emits its spectrum
  (`compileLight`: `LightInfo::banded`), one of a measured spectrum D65 through it at luminance 1
  (`spectrum_compilation.h`, `unitLightThrough`), one of a measured emission the table as it is at luminance 1
  (`emissionSpectrum`, `CumulativeSpectrum::ofTable`; one value the same power at every wavelength). An emissive
  material, the ambient light and a colour background of a lamp, a band or a measured emission emit its spectrum at
  luminance 1 too, times their brightness (`SceneCompiler`); a reflectance takes such a colour's RGB
- `LightModel` -- point, sphere, box, directional, spot, disc, tube, form or photometric light; color (only its
  chromaticity counts) and brightness: a point or sphere light of brightness 1 lights a white surface facing it at the
  distance 1 to white, a directional one everywhere, a box, disc, tube or form light emits a point light's light spread
  over its glowing area, a spot's bare emitter lights a white surface on its axis like a point light (its hull and
  shutter only take light away). Resizing keeps the light. A disc light has a radius, a rotation (its front the rotated
  +y) and may glow from both sides; a tube light a radius, a length along the rotated y and a rotation (`compileShape`).
  Any light may have a gel (a `Color`, optional: a transmission per linear sRGB channel, `gelTransmission`; the
  raytracer filters the light's spectrum by its reflectance spectrum, `LightInfo::gel`, a measured gel's by its
  transmittance, `LightInfo::gelSpectrum`), which its glowing object shows too.
  A form light has an object's `FormModel` (any but the plane), a scale per axis and a rotation, as objects have them;
  `compileLight` builds its `FormLightGeometry`, whose form the glowing object shares. A mesh comes from the resources
  (`SceneCompiler::lightMesh`); one of more than 576 faces lights by a tree of its facets (the raytracer's
  `FacetTreeEmitter`). A CSG form's operands
  take their meshes from there too (`compileLight`'s `MeshLookup`), its operands' materials are left out; one whose
  surface takes more than 576 facets (the default layer's 16 holes) lights by a tree as well. One that facets don't
  stand for (their area differs by more than a tenth between 48 and 96 steps) only glows: `glowingForm` gives its
  form, which the compiler keeps for the glowing object (`glowForms`, with the area: built and warned of once per
  form), and the area of its facets of 96 steps for its radiance; one that isn't finite, or with a mesh that isn't
  closed, or a layer of more than 64 operands, emits nothing
  and has no glowing object. Both with a warning in the log. The compiler takes a form light's radiance from the area
  its compiled light already has (`areaEmitterRadiance`), not from another geometry. A photometric light aims and rolls
  as a spot does and names its profile (`data/ies/<profile>.ies`, which `SceneCompiler` loads); its brightest direction
  lights as a point light of its brightness, less where the file's lamp dims with the tilt. It may have an opening
  (`PhotometricOpeningModel`, `PhotometricOpeningKind`: none, a point, the default; its file's luminous opening at a
  scale, the scene's units per metre; a rectangle or an ellipse of a size along its sides u, the profile's plane C = 0,
  and v, with a `height` along the axis a box with luminous sides or a cylinder; an ellipsoid of the three sizes; a
  `glow`, the least share of its brightest direction's radiance that it shows where the profile sends less, 0 by
  default, `"glow"` in the file; a
  file's opening has the file's height and solid, a lying cylinder among them: `compileOpeningSolid`, an
  `OpeningSolid`, whose form `openingSolidForm` the light takes as a convex form light's and the glowing object
  shares, its radiance the peak intensity per the area along the axis, `openingSolidRadiance`): `compileOpening`
  gives the raytracer's shape in the light's frame (two-sided where the profile lights behind it; none where the file
  gives no opening or isn't there), and `compileLight`, which takes the profile, then emits
  the radiance of the brightest direction's intensity over one side's area (`openingEmitterRadiance`, the glowing
  object's too): far away the light is the point light's. In a scene file `"opening": {"shape": "profile", "scale":
  100}` or `{"shape": "rectangle", "size": [1.2, 0.3]}` (`"ellipse"`; one number for both sizes; `"height"` for a
  box or a cylinder, 0 by default), `{"shape": "ellipsoid", "size": ..., "height": above 0}`, no key for a point.
  A box, disc, tube or form light may have a `LightTextureModel` (`texture`: a disc's, a tube's or a form's `image`,
  the form's by its texture coordinates, a box's `faces`, an image of `data/textures` per glowing face, its
  `LightTextureMode`: `Distribute`, the default, keeps the light's brightness, the image's mean 1 (a box face's as the
  turned image covers it, a form's over the image), a screen; `Filter` takes the image as a transmission, a slide that
  dims the light; and its `rotation` in degrees, counterclockwise seen from outside about each face's middle, a tube's
  and a form's about the axis), a box, a disc or a tube light a `honeycomb` (the cut-off angle in degrees, 0 for none:
  a softbox's grid), and each of the four a `falloff` (0 by default, an even glow: the exponent of the cosine by which
  the glow falls off towards the edge as seen, at the same power); `compileLightSurface` gives the raytracer's
  `LightSurface` with the images the compiler loads (`SceneCompiler::compiledLight`, which also lets it build its
  table of an image's brightness, `spreadByImages`, and weigh a form light's facets by it, `weighFacetsByImage`; an
  image that isn't there is an error in the log, its face plain). In a scene file `"texture": {"faces": {"-y":
  "name"}, "mode": "filter", "rotation": 90}` (box), `"texture": {"image": "name"}` (disc, tube, form), `"honeycomb":
  degrees`, `"falloff": exponent`.
  A spotlight has a target (it
  stays when the light moves), a roll and a `SpotModel`: the emitter and the shutter (`SpotOutlineModel`: a disc's
  radius or a rectangle's size, `SpotOutlineShape`), the length between them, a lens's focus (optional), barn doors
  (`SpotBarnDoorsModel`, optional: the opening's size and distance), the shutter's tilt (degrees about u and v, a lens
  tilting with it; `compileSpot` turns it less where the shutter would reach behind the emitter), the filter
  (`SpotFilter`: passthrough or a honeycomb with its cut-off angle), a gobo (`SpotGoboModel`, optional: an image of
  `data/gobos`, its `GoboPlane` and rotation, its colors a transmission per channel; `SceneCompiler` loads the image),
  a reflector (a `Color`, optional: the hull's mirror
  lining, its reflectance per bounce; `compileSpot` builds the raytracer's `SpotHull`) and whether its housing shows.
  `compileSpot` turns it into the raytracer's `SpotLightGeometry` (the axis towards the target, the side u level with
  the horizon, rolled), `spotRotation` into the Euler angles that turn a form around the y-axis into its frame,
  `spotAxisBrightness` tells how bright it lights a white surface on its axis 1 from the shutter (with the mirrored
  hull's bounces, the gel and the gobo's luminance where the gobo is given), `spotAngles` where its beam goes to each
  side far away (`SpotAngles`: the field and the part that is even, with the lens, the tilt and the barn doors; without
  the bounces, the honeycomb and the gobo). A directional light may show its disc in the background
  (`showsDisc`, with an angular radius: a sun) and have an anchor, where the UI shows it (UX only: it
  doesn't compile)
- `ObjectModel` -- `FormModel`, `PlacementModel` (scale, rotation in degrees, translation of the center or of the
  bottom: `Anchor`; `Anchor::Ground`: of the bottom, as high above the landscape's highest ground under it as y says),
  `MaterialModel`, `TextureTransformModel`, and `meshMaterials` (`MeshMaterialModel`s: a name and a
  `MaterialModel`), which replace materials of its mesh's file by their names. A mesh form whose name ends in `.obj`
  is an OBJ file with materials of its own (`mesh_materials.h`: `materialOfMesh` reads a `raytracer::MeshMaterial` as
  a `MaterialModel`: emissive with `Ke` or `map_Ke` (the colour at its largest channel as 1, that channel the
  brightness), a clear dielectric of the index `Ni` with `d` below 1 or `illum` 4, 6, 7 or 9, a metal with `Pm` 1
  and no image of it, `Kd` or `map_Kd` its F0, matte without `Ks`, `Ns`, `Pr` and `Pm`, else plastic of the metalness
  `Pm` with the F0 of `Ni` (1.5 where it is
  1 or less); the roughness `Pr`, or 1 - sqrt(`Ns` / 1000), or 0.5; `map_Kd` the diffusion's image, `map_Pr` the
  roughness's and `map_Pm` the metalness's (one of its channels with `-imfchan r`, `g` or `b`), by their file names in
  `data/textures`; the
  cutouts `map_d` and the normal map are no material's but the mesh's own, `raytracer::Mesh::setCutout` and
  `setNormalMap`: a replacement keeps them; `meshMaterials(mesh, replacements)` the file's materials in
  its order, replaced where a replacement has the name). A name that ends in `.gltf` or `.glb` is a glTF file, whose
  materials read by glTF's metallic-roughness model (`MeshMaterial::gltf`): their factors multiply their images
  (products), the roughness is the square of the file's, the emission an emittance channel beside the rest; its images
  are named `<file>#<index>`. The object's own material is that of the facets without one
- `FormModel` -- a `FormKind` (sphere, box with its texture mapping, plane, disc, cylinder, cone, capsule, round cone,
  round box, rounded cylinder, torus, capped torus, link, pyramid, wedge, triangular and hexagonal prism, octahedron,
  quartic sphere, Goursat's surface, lathe, mesh fitted to a size, CSG, CSG layer, tube path, landscape, tree) with the
  proportions the placement's scale can't give it, as whole sizes and degrees. `FormModel::of(kind)` has a kind's
  defaults, some of them its own:
  start from it instead of setting `kind` alone. `form_compilation.h` (`compileForm`) makes the raytracer's form: a
  cylinder is a `CappedCone`, a capsule a `RoundCone`, a pyramid a `TruncatedPyramid`; parameters that don't fit
  together (a rounding larger than the box) are taken as far as they do. A lathe has a profile (up to
  `raytracer::Lathe::MaxPoints` = 64 points (radius, height) in the form's space; `sameProfile` compares two) and the
  smoothing angle in degrees; its default is a vase. A CSG form has an operation (union, intersection, difference: the
  raytracer's `CSGOperation`) and two `FormOperandModel`s, a solid (not a disc; a mesh where it is closed) with its
  `PlacementModel` in the CSG form's space, CSG forms among them up to `CSGNode::MaxDepth` deep (`csgDepth`); its
  default is a death star. It compiles to a `CSGNode` (none where an operand isn't a solid). One without operands, as
  the explorer has it while its operands are picked, is written and read as that (`"operands": []`; two or none) and
  compiles to nothing. An operand (a layer's too)
  may have a `MaterialModel` of its own, for its surface where its form's operands don't have one; without it, it has
  the material around it (the outer operand's, the object's). `compileForm` numbers these materials from 1 in the order
  of `operandMaterials` (an operand before its form's operands, a layer's copies alike) and gives the numbers to the
  raytracer's operands. `sameShape` compares two forms but for what these materials are (whether an operand has one
  counts: it changes the numbers). A mesh operand is borrowed from the resources (`compileForm`'s `MeshLookup`, which
  `SceneCompiler` answers by `Resources::getMesh`; without it a mesh operand doesn't compile) and fitted to its size as
  an object is (`fittedScale`). A CSG layer has positives (`operands`) and `cutouts`, `FormOperandModel`s that are
  finite solids (not a plane or a disc; closed meshes, CSG forms and layers among them), each repeated on its grid
  (`count` and `spacing` per axis, the copies around where its placement puts it, each with a form of its own, but the
  copies of a mesh, which share it); its default is a perforated plate. It compiles to a `CSGLayer`, positives first
  (none without positives or with more than `FormModel::MaxLayerOperands` = 2^20 solids in all, `layerOperandCount`).
  The operand bits of nodes and layers within each other (`operandBits`: a node takes one, a layer its index's) fit in
  `SpanBound::OperandBits` = 32, or the form doesn't compile. A tube path (`FormKind::TubePath`) is a tube of a radius
  (`tubeRadius`) along a polyline (`path`, from 2 to
  `FormModel::MaxPathPoints` = 65 points in the form's space; `samePath`), round at its ends and bends: it compiles
  to a `CSGLayer` of capsules, one per segment, and counts as a CSG form wherever those are told apart (a form
  light of it is one light of all its strokes: neon letters; its default an N). `bottomLift` is how far the bottom
  anchor lifts a form:
  half its height, but a CSG form's bounds are its operands' and a lathe's its profile's, which may lie off its origin,
  so by their bottom; a CSG form with an intersection in it by the lowest point of its facets (`BottomDetail` = 48
  steps), as an intersection's bounds reach beyond it (a lens of two spheres)
- `LandscapeModel` (`FormModel::landscape`) -- what a landscape is generated from: a seed, its sides, height, how far
  apart its hills are, roughness, ridges, warp, a shore, erosion (how long times how strong), the steepest slope, depth
  and resolution, all in the landscape's space before its placement. Nothing generated is in the model or the file.
  What lies on it by height and slope is its material's (`ChannelKind::Layers`), its water another object. It stands by
  its sea (y = 0) whatever its anchor. Its `clearings` (`ClearingModel`, `ClearingShape`: a rectangle, a disc, an
  outline, or `objects` by their names) keep places level, with a margin, a width over which they blend and a height
  (none: the mean of the ground there, or the objects' lowest point). A clearing by objects is the convex outline of
  their forms' boxes in the landscape's space, and follows them. `compileLandscape` (`landscape_compilation.h`) makes
  the raytracer's `LandscapeParameters` of it. `SceneCompiler` takes the mesh from `Resources::getLandscape`, changes a
  landscape in place where it or an object it names changes (`updateLandscapes`: the others keep their meshes), warns of
  a name that no object has, and tells its lowest and highest point, its clearings' heights, its memory and its time
  (`CompiledLandscapeInfo`). While an edit is dragged (`apply(model, quick)`) its mesh has every n-th grid point, at
  most 128 cells a side (`quickCoarseness`); the same model applied without `quick` brings the full one
  (`hasQuickForms`). A step then takes 0.09 s for 512 x 512 cells, of which the heights are most (1024: 0.27), and 0.02
  to 0.05 s where only a clearing moves. A landscape as a light, a fog or a CSG operand knows no objects
  by name. Its `cuts` (`LandscapeCutModel`, `CutShape`) are taken out of it: a finite solid in its space, repeated on a
  grid like a CSG layer's operand, or the upright box around `objects` by their names, turned as they fill it best, with
  a margin (`landscapeCuts`). The walls are the landscape's material or one of their own, numbered after those of the
  mesh (`cutMaterials`). A cut landscape is a CSG form (`isCutLandscape`, `compileCuts`: a `raytracer::CutMesh`) and no
  mesh any more; one whose cuts don't compile stays whole and tells it (`cutsMissing`). Objects with the ground as their
  anchor stand on a cut's floor, so they don't count among the objects a cut follows; plants stay off its opening
- `TreeModel` (`FormModel::tree`) -- what a tree, a bush, a fern or a tuft of grass is grown from: a seed, the trunk
  (height, radius, flare, how many, lean, forks, bend, wobble), the crown's shape, the levels of branches
  (`TreeBranchesModel`), the leaves (`TreeLeavesModel`) and the detail; `compileTree` (`tree_compilation.h`) makes the
  raytracer's `TreeParameters` of it. It stands by its foot whatever its anchor. The object's material is its bark, the
  leaves' one of its mesh's, `TreeModel::LeavesMaterial` ("leaves"), which `ObjectModel::meshMaterials` replaces as a
  file's. `treePreset` (`tree_presets.h`) gives the form, bark and leaves of a broadleaf (the model's defaults), a
  conifer, a birch, a bush, a fern and grass: where to start from, not in the file. Their leaves are measured ones,
  read from the working directory (`data/spectra/leaf-*-reflectance.csv` and `-transmittance.csv`: broadleaf, light,
  needle, grass, and dry for the withered leaves), or of a picked colour where the files aren't there (the tests);
  broad leaves (broadleaf, birch, bush, fern) with a sheen of 0.04 at a roughness of 0.3 over `leaf-*-body.csv`,
  needles and grass without (the sheen's rays cost a crown's preview a fifth more CPU time);
  `treePresetForm` gives the tree alone and reads no file (which preset a tree is, asked every frame). Bark is a solid noise in the
  object's space, or, with a `SolidNoiseModel::tubeRadius` (the branch's radius on which its sizes hold), wound around
  the trunk and each branch, which its grooves then follow (the presets' and the Interior's barks). A tree has no
  inside: no CSG operand
  and no fog; as a light it glows. `SceneCompiler` changes it in place (`updateTrees`), as a landscape.
  Its `condition` (`TreeConditionModel`) is what it went through, by cause: the shade its lower branches died in, the
  drought that dries its crown out from the top, how long it has been dead and how long its kind takes to rot, how long
  moss takes to cover its dead wood (`mossYears`, 0: none), how many bracket fungi grow on a metre of its dead
  trunk (`fungi`, 3), a `StormModel` (the wind at the treetops, where it came
  from, how long ago), how well its roots hold and how strong its wood is. `tree_damage.h` computes the raytracer's
  `TreeDamage` of it: `decayAfter` (the wood's lost density over the years), `criticalWinds` (the winds that uproot and
  that break it, by its shape), `treeDamage`. The wood where it broke, the roots' earth, its withered leaves and the
  fungi are
  materials of the mesh as its leaves are (`TreeModel::WoodMaterial`, `EarthMaterial`, `DeadLeavesMaterial`,
  `FungiMaterial`).
  Moss is a layer over the bark's, the wood's and the earth's own colour and bumps where they face up (`mossy`,
  `moss.h`, a `ChannelKind::Layers`), which the compiler adds to what it compiles, never to the model
- Trees of their own on a landscape (`Anchor::Ground`): one that its storm fells comes to lie along the slope and beside
  what stands there, as the landscape's plants do (`fellTrees`, `falling_trees.h`); its object stays where it is, its
  mesh takes the fall. They fall before the plants, which keep off their trunks. The order in the compiler: the ground
  without pits, the trees of their own (`CompiledLandscape::felled`), the plants, the pits of both, all plants onto the
  dug ground (`settlePlants`), then the trees' meshes (`showTrees`; `CompiledTree::parameters` as on level ground,
  `shown` as it lies). A tree that nothing leaves room for stands and lost branches (`CompiledTreeInfo::held`)
- `PlantsModel` (`ObjectModel::plants`, a landscape's alone) -- a kind of plant on a landscape: any finite form with its
  materials (`PlantModel`), a seed, how many different ones (`variants`, trees by the seeds from their own on), density,
  spacing, sizes, limits by the ground's height and slope. Where they stand is computed (the raytracer's `placePlants`,
  `plants_compilation.h`), never in the model or the file: another seed of the landscape moves the ground from under
  them. They keep their crowns out of its clearings and their spacing to each other and to the kinds before them in the
  list. The compiler places them as `SceneObject`s after the model's, with the landscape's pass index (a click on one
  selects the landscape), each variant's mesh shared, sizes in the landscape's units and turned with it
  (`plantTransform`); `updatePlants` places them anew where the ground, the clearings or what `samePlaces` compares
  changed, else only shades them (`shadePlants`). Glowing ones light the fog (`CompiledPlants::glows`), also by a
  part of their mesh alone (glowing fungi). They have no part in heat plumes (a plant has no temperature of its own) and
  scattering groups. The compiler has all trees that are missing grown at once (`addTrees`, `Resources::growTrees`)
  `PlantsModel::dead` is the share of a kind's trees that died, as many each year, and `ObjectModel::storm` (a
  landscape's) the storm that all its trees of one trunk went through; bushes, ferns and grass bend. It meets the trees
  from upwind on (`WoodShelter`, ForestGALES' edge and gap factors): one at the wood's edge or behind a gap has up to
  2.5 times the wind's force of one deep within, and each that falls shelters no other any more, so swathes fall. The
  wood goes on beyond the landscape's sides where trees stand up to them. `damagePlants`
  (`plant_damage.h`) gives each tree its fate by where it stands (`TreeChances`: how its ground, its trunk and its gusts
  differ) and turns what fell to where it lies (`findFall`; one that has no place to fall lost branches only): a
  `PlantFate` with its damage, its moss and the pit it left (the landscape's bare earth is its material "earth", which
  its `meshMaterials` replace). A drought hits some of a kind's variants harder than others. Damages come in steps, so
  that many trees share a mesh: a `PlantPlace::variant` of the compiled plants is the index of its form, one per variant
  and state (`damageForms`). A tree of a kind keeps its kind's own `condition` too (shade)
- `MaterialModel` -- a `MaterialType` (matte, plastic, metal, dielectric, subsurface, emissive, translucent) sets the
  channels from its parameters (`typeChannel`); `ChannelModel` overrides replace them (constant, texture, as its colour or one of
  its channels as a grey, `imageChannel`: a roughness packed in an image's green, an `HDRImageChannelShader`; noise,
  solid noise, normals, product, layers by place, see below). A plastic's `metalness` (0 to 1, or an image in the
  metalness channel: bare metal beside paint) is the share of it that is a metal of its colour; other types have none
  unless their channel is overridden. A dielectric absorbs by a color and a distance: white light has `absorptionColor` after
  `absorptionDistance` inside (white, the default, is clear glass). `absorptionLengths()` are the lengths per linear
  sRGB channel, the distance over -ln of the
  channel (kept within `MinTransmission` = 1e-6 and 1 less it); the compiler gives them to the transmittance channel
  with the distance in w (`compileMaterial`: the raytracer upsamples the color the light has after it, or takes a
  measured color's spectrum, `transmittanceSpectrum`), an override's lengths without (w 0). Subsurface is plastic that
  scatters: `scatteringDistance` (scene units, 0: none) times `scatteringTint` are the mean free paths per linear sRGB
  channel, `scatteringLengths()` (the subsurface channel, which the compiler gives the raytracer only where the type
  scatters, `scatters()`, or for an override: the others don't scatter). A dielectric with a `cloudiness` above 0 is
  milk glass: its diffusion is the color times the cloudiness (in linear sRGB), spread by the scattering lengths; at 0
  it has neither. Where a material scatters, `subsurfaceMethod` (`ScatteringMethod`: profile or random walk, the
  compiler maps it to the raytracer's `SubsurfaceMethod`) and `anisotropy` (the walk's Henyey-Greenstein g, within
  `MaxAnisotropy` = 1, the function's own range) tell how. Translucent is matte with `translucency`, the share of the
  diffuse light that passes to a thin surface's other side (the translucency channel, a grey; null in the raytracer for
  the other types unless overridden). With a `transmitted` colour in the share's place it has two sides
  (`twoSided()`): the colour is what it reflects, `transmitted` what it lets through, as a leaf's two are measured
  (`two_sided_colors.h`, `TwoSidedColors`: the diffusion is their sum, the translucency what passes per that sum, per
  linear sRGB channel or, with a measured spectrum among them, per nanometre; together at most 1, with a warning in
  the log once per pair, `SceneCompiler::brightTwoSided`). For two measured sides the compiler gives the raytracer
  what passes and the sum as colour spectra (`ObjectShader::Material::translucencyWhole`), which takes the share from
  their means at a hit's wavelengths: a table of the share would be averaged apart from the sum, 11 % off for a
  leaf's transmittance on its red edge. A `sheen` (0 by default: none) is a gloss on both sides, a leaf's wax: the
  specular channel's F0 with the reflectance 1 and the material's `roughness` (`glossy()`); the raytracer couples the
  diffuse base to it and lets the far side's light in by its Fresnel transmittance, as for any lobe. A measured
  leaf's colour under a sheen is its reflectance below the surface (`leaf-*-body.csv`): its whole reflectance holds
  the surface's 0.04 already, and the leaf pales where it is dark (blue, red). Emissive glows in its color times `brightness` (0 or more; the compiler scales an
  overridden emittance channel too). A metal may be a measured one (`metal`: copper, gold, aluminium, iron or silver) in
  place of its colour: its specular channel is the metal's F0 as a measured spectrum (`metal_spectra.h`:
  `metalReflectance`, the exact equations of its index every 5 nm, built once per metal), and the compiler gives its
  material the reflectance at F82-tint's edge as another colour spectrum (`metalEdgeReflectance`,
  `ObjectShader::Material::edgeSpectrum`), unless the specular channel is overridden (`measuredMetal`). A dielectric may
  disperse (`dispersion()`, the compiler's `ObjectShader::Material::dispersion`): as a named glass (`glass`: N-BK7, F2,
  SF11, water or diamond), whose index replaces `ior` (`effectiveIor()`: the refraction eta, the specular channel's F0;
  picking a glass sets `ior` to it too), or by an `abbeNumber` around its `ior`, above the least that keeps every index
  from 380 to 780 nm above 0 (`Dispersion::leastAbbeNumber`: 0.22 for an ior of 1.5; at or below it `dispersion()` gives
  none); neither by default, and the other types don't disperse. A dielectric may have a thin film (`filmed()`:
  `filmThickness` in nanometres above 0, `filmIor`, 1.33 by default), its thickness times the film channel (an image or
  noise: `ObjectShader::setFilm`); a soap bubble is a sphere of the ior 1 with a film
- Bumps: `MaterialModel::bumpHeight` (scene units, 0: none, any type's; below 0 hollows for hills) times the bump
  channel, which is as any other: a solid noise unless it is overridden, by an image, noise, a product, layers. The
  compiler makes it the raytracer's normal channel (`ObjectShader::Material::normal`), a `BumpShader` over the compiled
  channel, where `bumpy()`: not for a height of 0 or one value everywhere
- `ChannelKind::SolidNoise` (`SolidNoiseModel`, the raytracer's `SolidNoiseShader`) -- a grey noise that fills the
  object's space, in lengths of the scene, for any channel: how large its largest features are along the object's axes
  (longer along one: grooves, as bark has them), smooth or ridged, how many octaves of smaller ones lie on them and how
  strong each is as a share of the one before (`detail`), and a seed. With a `tubeRadius` it is the raytracer's
  `TubeNoiseShader`: wound around a tree's trunk and branches (y along them)
- Water is a `dielectric` plane (a lake, the sea) or box (a pool; let it reach into its walls and floor), no kind of its
  own: an `ior` of 1.333, an `absorption` (its colour after a distance), and waves. Deep water may be a black `plastic`
  of a `specular` of 0.02 (Outdoors' sea). Alien Sky's lake is water (dark after 0.01, so its shallow bed takes no light and no nets of it)
  with the waves of a wind of 1 m/s over 100 m
- `ChannelKind::Waves` (`WavesModel`, the raytracer's `WaterWavesShader`) -- the waves that a wind raises on water, for
  the bump channel, by their causes: the wind 10 m above it (m/s), where it comes from (270: the west), how far it has
  blown over the water (none: as far as the object reaches along the wind, for a plane the open sea), the time and a
  seed. They have a height of their own, whatever the `bumpHeight` (`MaterialModel::wavy`), and are as large as the
  scene's metres (`HeatModel::unitsPerMeter`, which changes them in place: `hasWaves`). Where the object's top is level
  they are its surface: `SceneCompiler::raiseWaves` gives it a `WavyForm` once it stands, and again when it moves; equal
  waters share one `WaterWaves` and its foam (`CompiledSea`). In a layer or a product they are heights like others,
  times the `bumpHeight`, in the normals alone
- `ChannelKind::Layers` -- a channel that picks between others by place: `ChannelModel::layers`, the lowest everywhere,
  each one above it where its `place` says (`LayerPlaceModel`: from and up to a height of the scene, from and up to a
  slope in degrees, 0 level, 90 a wall, 180 a ceiling, each blending over a range, and a share of that surface, `cover`,
  in patches of a size or evenly mixed). `layered()` and `patched()` tell what applies, the raytracer's `LayeredShader`
  does it (`compileLayerPlace`). Layers nest and hold textures, noise and products; a measured colour in one takes its
  RGB

## Scene files (`scene_json.h`, `scene_file.h`)

Two objects of a scene must not have a face in one plane where rays pass from one into the other: which of the two a
ray finds first is then a matter of its rounding, a pattern of dots in rings (the Infrared Garden's pond, the bottom of
its water in the plane of its bed's top: some rays met the bed in the water, some below it, each group of wavelengths
its own; now a millimetre of air lies between them).

`data/scenes/*.json`, described by `data/scenes/scene.schema.json`. The reader allows comments and trailing commas,
rejects unknown keys and numbers that a `Float` doesn't hold (1e999) and reports the first error with its path
(`lights[2].color: ...`). `saveSceneFile` writes `<file>.saving` and renames it once it is written whole, so a save that
fails leaves the old file. The writer leaves out defaults,
puts what fits in 120 columns on one line, writes floats at their shortest (they read back the same) and 8-bit sRGB
colors as `#rrggbb`; reading what it wrote gives the same model, and writing that again the same text. A CSG form is
`{"type": "csg", "operation": ..., "operands": [{"form": ..., "placement": ...}, ...]}`; the reader takes JSON 64 levels
deep (Boost.JSON's default is 32), as deep as CSG forms nest. A CSG layer is `{"type": "csg-layer", "positives": [...],
"cutouts": [...]}`, each operand `{"form": ..., "placement": ..., "count": [nx, ny, nz], "spacing": [dx, dy, dz]}`; an
operand of either may have a `"material"` as an object has. A texture channel is `{"texture": name, "linear": true, "wrap": ..., "channel": "red" | "green" | "blue"}` (the
channel written where it isn't the colour, `"color"`). An object may have `"materials": {name: material, ...}`,
which replace its OBJ mesh's materials of those names (`{"type": "mesh", "name": "sofa_02.obj", "fit": 2.3}`). A lathe
is `{"type": "lathe", "profile": [[r, y], ...],
"smoothing": degrees}`, a tube path `{"type": "tube-path", "points": [[x, y, z], ...], "tubeRadius": r}`, a
landscape `{"type": "landscape", "seed": 1, "size": [10, 10], "height", "featureSize", "roughness", "ridges", "warp",
"edge", "erosion", "steepest", "depth", "resolution", "clearings": [{"shape": "rectangle", "position": [x, z], "size":
[sx, sz], "rotation"}, {"shape": "disc", "position", "radius"}, {"shape": "outline", "points": [[x, z], ...]}, {"shape":
"objects", "objects": [name, ...]}], "cuts": [{a CSG layer's operand}, {"objects": [name, ...], "margin",
"material"}]}` (all optional but the points and the objects, the seed always written; each
clearing also with a `"margin"`, a `"blend"` and a `"height"`), a tree `{"type": "tree", "seed": 1, "height",
"trunkRadius", "flare", "stems", "stemVariation", "lean", "leanVariation", "forks", "forkAngle", "bend", "wobble",
"crown": "cone" | "sphere" | ..., "thinning", "branches": [{"count", "perWhorl", "arrangement": "around" | "flat",
"bare", "length", "lengthVariation", "angle", "tipAngle", "angleVariation", "turn", "bend", "wobble"}, ...], "leaves":
{"shape": "oval" | "lobed" | "needle", "count", "share", "size", ...}, "detail", "condition": {"shade", "drought",
"yearsDead", "yearsToRot": 40, "mossYears": 40, "fungi": 3, "storm": {"speed": m/s, "direction": 270, "yearsAgo"},
"anchorage": 140, "strength": 40}}` (all
optional, the seed always written; without `"branches"` a broadleaf's two levels). A landscape's object may have a
`"storm"` too, and `"plants": [{"name", "form",
"material", "materials", "seed": 1, "variants": 3, "dead": 0, "density": 0.05, "spacing": 1, "size": [0.8, 1.2],
"height": [from, to], "slope": [0, 45]}, ...]` (null for no limit of a height), an object's anchor may be `"ground"`. A
colour may be a lamp, `{"lamp": "F11"}` (`sodium`, `mercury`, `neon`, the CIE's names: `F1` ... `F12`, `FL3.1` ...
`FL3.15`, `HP1` ... `HP5`, `LED-B1` ... `LED-V2`), or a narrow band, `{"band": {"peak": nm, "width": nm}}` (the width 0
by default: a line), or a measured spectrum, `{"spectrum": "cie-tcs09"}` (the file `data/spectra/cie-tcs09.csv` from the
working directory, read once per scene file: a wavelength in nm and a value per line, by commas, semicolons or white
space, `#` comments, evenly spaced; the first comment line before the values its name in the explorer, `spectrumLabel`;
its values fractions within 0 and 1, `SpectrumQuantity::Fraction`: a file in percent or with a negative value doesn't
read, the error names the line and the value) or `{"spectrum": {"start": nm, "step": nm, "values": [...]}}` (the step
needed for two values or more), or a measured emission, `{"emission": "cie-d50"}` (a file of `data/emissions`, the same
format, its values 0 or more, `SpectrumQuantity::Power`) or `{"emission": {"start": nm, "step": nm, "values": [...]}}`;
either may be parametric, `{"bands": [{"peak": nm, "width": nm, "height": 1}], "edges": [{"wavelength": nm, "width": nm,
"below": 0, "above": 1}]}` (the defaults written as here: left out; `{}` is 1 everywhere). A light's `"gel"` is a colour
(any light's; a spot's was there before). A material's `"metal"` (metal: `"copper"`, `"gold"`, `"aluminium"`, `"iron"`,
`"silver"`; written for a metal), `"translucency"` (translucent; or `"transmitted"`, a colour, in its place, then not written), `"sheen"`
(translucent, 0 to 1, written above 0, and the `"roughness"` with it), `"cloudiness"` (dielectric; its `"color"` and
`"scattering"` are written only above 0), `"brightness"` (emissive, written where it isn't 1), `"glass"` (dielectric:
`"bk7"`, `"f2"`, `"sf11"`, `"water"`, `"diamond"`; its `"ior"` is the glass's index where the key is missing, and
written only where it differs) and `"abbeNumber"` (dielectric, above 0 and, without a glass, above the least its ior
allows; written where it is), `"film"` (dielectric: `{"ior": 1.33, "thickness": nm}`, written where the thickness is
above 0), `"method"` (`"profile"`, `"randomWalk"`) and `"anisotropy"` (written where it scatters and they aren't the
defaults). Its `"absorption"` is `{"color": ..., "distance": above 0}` (a dielectric's, left out for clear glass, also
read as that without the key), its `"scattering"` `{"color": ..., "distance": 0 or more}` (the tint; written where it
scatters). Any type's `"bumpHeight"` is a number (written where it isn't 0), its `"channels"` have a `"bump"`. A solid
noise is `{"solidNoise": {"size": 0.2, "shape": "smooth" | "ridged", "octaves": 4, "detail": 0.5, "seed": 1,
"tubeRadius": above 0}}` (all
optional; the size a number or one per axis, above 0; size and seed always written), waves `{"waves": {"wind": 5,
"direction": 270, "fetch": metres above 0, "time": s, "seed": 1}}` (all optional, without a fetch the open sea; the wind
always written). A channel in layers is `{"layers":
[<lowest>, ...]}` from the bottom up, each `{"channel": <channel>, "height": [from, to], "heightBlend", "slope": [from,
to], "slopeBlend", "cover", "patchSize", "patchSoftness", "seed"}` (null for no limit of a height; all but the channel
optional and an error on the lowest). The camera's `"sensor"` (`"silicon"`, `"infrared"`, `"color-infrared"`,
`"color-infrared-film"`, `"intensifier-2"`, `"intensifier-3"`, `"ultraviolet"`, `"thermal"`), `"palette"`,
`"automaticGain"`, `"temperatureRange": [coldest, warmest]` and `"device"` (`{}` is a usual one; an intensifier's
`"signalToNoise"`, `"resolution"`, `"haloDiameter"`, `"exposureTime"`, `"roundWindow"`, a thermal camera's `"pixels"`,
`"noise"`; an error with the other sensors); a material's `"beyondVisible"` (`{"nearInfrared": 0.5, "ultraviolet":
0.05}` or `{"spectrum": "usgs-lawn-grass"}`) and `"heat"` (`{"substance": "wood", "thickness": mm, "emissivity": 0.2,
"refractionIndex": 4, "efficacy": 12, "temperature": ...}`); an object's `"temperature"` (a number or `{"value": 22,
"conductance": 5, "pattern": <channel>, "span": 9}`, a conductance only with a value), a light's (a number; not a
point's or a directional one's, which have no glowing object) and its `"efficacy"` (not a directional one's); a fog's
`"dropletSize"`; the scene's `"heat"` (`{"air": 8, "sky": -35, "wind": 2, "whiteIlluminance": 500, "dailyRange": 11,
"humidity": 50, "pressure": 101.325, "unitsPerMeter": 1}`). A colour background may have a `"brightness"` beside its
`"color"` (written where
it isn't 1; an image's and a sky's are inside theirs) and `"environmentLight": true` (an error with an image or a sky
with air, which always are one). A sky's `"air": false` and `"stars": {"seed": 1, "brightness": 1e6, "galaxy": 1,
"galaxyTilt": 62.87, "galaxyNode": 282.86, "galaxyCenter": -32.93}` (all optional, the seed always written; `{}` are the
default ones), its `"airglow": 1` (without air it counts
for nothing), its `"sun": {"temperature": 5772, "radius": km, "brightness": 1, "distance": km, "period": days, "start",
"eccentricity", "nearest"}` (the planet's own orbit; the Earth's by default), `"suns"` (a list of
such with an orbit, `"distance"` and `"period"` required) and `"bodies"` (a list of `{"name", "around": "planet" |
"sun", "distance", "period", "inclination", "node", "start", "eccentricity", "nearest", "radius", "surface": "rock" |
"gas", "color", "seed", "brightness", "plains", "craters", "axialTilt", "rotationPeriod", "rings": {"inner", "outer",
"color", "opacity"}}`, all optional; a gas one's `"bands"` and `"turbulence"` in place of the plains and craters, an
error with the other surface). Its `"clouds"` are a list of `{"name", "kind": "cirrus" | "altocumulus" | "stratocumulus"
| "cumulus" | "cumulonimbus", "seed", "cover", "height", "thickness", "size", "distance", "rain", "windSpeed",
"windDirection"}` (all optional,
the rest its kind's defaults; an error without air). An environment light's background may have `"portals"` beside it, a
list of `{"name", "position", "rotation", "size": [width, height]}` (the position and a size above 0 required, the
rotation written where it isn't 0); with a `"color"` or an airless sky that isn't an environment light they are an
error, and a model's portals aren't written for one. The `"ambient"` light has a `"color"` and a `"brightness"`, or a
`"backgroundShare"` in their place. A directional light's `"showsDisc"` is written with an angular radius alone. The
scene's `"fog"` is a list of `{"name", "distance", "color", "anisotropy", "shape": "everywhere" | "box" | "ellipsoid" |
"form", "position", "rotation", "size", "softness", "form", "scale", "falloffHeight", "baseHeight", "wisps", "wispSize",
"wispSeed"}`, all optional but a form shape's `"form"` (as an object's, not a disc); the size needs a box or an
ellipsoid, the form and scale the shape `"form"`, the position, rotation and softness any of the three (an error
without). Deprecated and still read: both as a number or `[r, g, b]` of lengths, whose largest becomes the distance,
with the absorption color exp(-distance / length) (0 for a length of 0; without a length above 0 black after 1) or the
tint length / distance (white without one), in linear sRGB; the writer writes the new form. Boost.JSON's reader opts the
library into exceptions (`/EHsc`); only its non-throwing overloads are used. vcpkg builds Boost.JSON with MSVC: under
clang-cl, `scene_json.cpp` undefines `BOOST_JSON_NO_DESTROY` before the headers, so that they declare the default memory
resource as the library defines it (else clang-cl doesn't link).

## Compiler (`SceneCompiler`, `light_compilation.h`)

`SceneCompiler::apply(model)` brings the raytracer's `Scene` to the model on the worker thread (`Raytracer::
enqueueWork`) or before rendering starts. A model whose structure differs from the last one (objects, names, forms but
for what their operands' materials are, light types) rebuilds the scene, as does another scene after a file that
didn't load (`Resources::retriesLoads`); a rebuild fetches all its files between `Resources::startBuild` and
`finishBuild`, which releases what the last two scenes don't use (edits in place fetch theirs as they come and
release nothing): the glowing objects of sphere, box, spot, disc,
tube and form lights and of photometric lights with an opening first (a disc light's a `Disc`, glowing from its front
only unless two-sided; a tube light's a `CappedCone` of equal radii; a form light's its form, another kind or mesh of
which rebuilds too, as any change of its CSG form; an opening's a `Disc` scaled to an ellipse's half axes or a flat
`Box` whose top face lies in a rectangle's plane, both of its faces glowing where it is two-sided: another kind of
opening, or another profile under a file's opening, rebuilds, and `CompiledObjectInfo::profile` tells the explorer
what the file gives),
in the lights' order, then the objects (as the former code scenes did, so their KD-trees and ray counts
stayed the same). A spot's is its opening (a `Disc`, or a flat `Box` whose top face lies in the shutter's plane, turned
with its tilt) or with its housing the loft from the emitter's outline (a point emitter's center) to the shutter's (a
`CappedCone` between discs, a `TruncatedPyramid` between rectangles, `Mesh::buildLoftMesh` between a disc and a
rectangle and for a tilted shutter or barn doors: its top tilted, the flaps as slabs), black paint (0.04) glowing from
its top cap (`TopCapShader`, the emitter's radiance: the raytracer makes it depend on the direction); a change of its
placement or luminaire replaces its form. Otherwise, it updates what differs (`updateInPlace`): lights (in place: the
emitters keep pointing at them; an edit of what a light sends, its brightness, colour or gel, keeps what takes long to
build, a form light's facets or tree, an image's table and the facets' weights by it, and a move a form light's; a form
light that begins or stops to glow needs a rebuild, `LightUpdate`),
placements, materials (the object's shaders recompiled, with its CSG form's operand materials, or its mesh file's
with their replacements, `numberedMaterials`: the materials a hit's number names,
`ObjectShader::setOperandMaterials`), texture transforms, the ambient light and the background (an image only turned or
brightened keeps its sampler, a sky only turned (north) or brightened, or with the sun below the horizon at another
elevation, its model and sampler; a sky's suns and moons, directional lights, are the scene's last lights, after
the model's, and change in place: another number of them, as where a background becomes a sky, rebuilds; its portals
become the scene's,
`SceneShader::setEnvironmentPortals`: each rectangle's middle and its edges along the turned x and y axes, the first
`EnvironmentPortals::MaxPortals` = 32, with a warning beyond, none for a colour that isn't an environment light; an
ambient light that follows the background is set anew with it), and updates the scene graph for the
objects and glowing objects that moved (`Scene::updateSceneGraph`). Objects of one scattering medium share a group
(`updateScatteringGroups`, `ObjectShader::setScatteringGroup`): the finite objects with a subsurface channel whose
`MaterialModel`s are equal and whose world bounds touch or overlap (within `TouchingMargin` = 1e-3 of the larger one's
longest side), and those they touch in turn; an object alone has none. They are grouped anew after a rebuild and
whenever an object's placement, material or form changed (the objects' own materials: operands' materials don't group).
The inner shaders of products live in the compiler per object (replaced after the shaders that sample them), the noise
generators by kind and seed with the shaders that sample them (shared: the compiler looks them up by weak pointers, so
a seed that no shader has any more frees its generator). `compileLight` and `emitterRadiance` turn a `LightModel` into
a `LightInfo` (spectral
colors keep their `EmitterKind`) and the radiance its emitter shows. A material channel's measured spectra go to the
scene's colour spectra (`SceneShader::addColorSpectrum`) once per table and use (`colorSpectrumIndex`: as a reflectance,
the table as it is, for the diffusion, reflectance, specular and translucency, but kept within 0 and 1 with a warning in
the log, `reflectanceSpectrum`: values written into a scene or summed bands may exceed 1, and a surface that reflects
more light than arrives gives its paths light, which the raytracer then never cuts; a gel, a spot's reflector, a sky's
ground, an absorption colour and a scattering tint alike; as light, D65 through it at its colour's
luminance, for the emittance alone, as the raytracer's RGB emittances are D65 through their reflectance), and an
emittance alone of a lamp, a narrow band or a measured emission its spectrum at luminance 1 (as light, by that colour:
`emittedSpectrum`; a lamp in a product takes its RGB); the channel's `ChannelSpectrum` names it: a constant alone (its
shader the spectrum's colour, for what takes RGB), a product's constant spectra multiplied into one table every nm,
times its other factors (their RGB upsampled, the spectra's colour in the albedo's RGB). Milk glass keeps a measured
colour as one, times the cloudiness. A dielectric's measured absorption colour and a scattering material's measured tint
(not overridden) go there too, as reflectances: the transmittance's and the subsurface channel's spectra, with the
distance in the constant's w (`transmittanceSpectrum`, `subsurfaceSpectrum`: the raytracer takes the lengths per
wavelength from them). The ambient light's and the background's measured colours, lamps, narrow bands and measured
emissions go there as light, held by them (`ambientSpectra`, `backgroundSpectra`): the background a
`ColorSpectrumBackgroundShader` times its brightness (an RGB colour background too; as an environment light within a
`ColorEnvironmentShader`), the ambient light scaled to its brightness per the colour's luminance (`setAmbientLight`;
one that follows a colour background takes that colour's spectrum, an image's or a sky's `meanRGB()`). Spectra added as
light count in the raytracer as banded lights do (`SceneShader::addColorSpectrum`'s `light`: the clamp's weights, the
line concentration). An emissive material's `brightness` scales its emittance: a constant's value (still prepared once),
an alone spectrum by `ChannelSpectrum::scale`, another shader by a factor. A sky's measured ground gives the model its
means over the bands (`SkyShader::groundAlbedo`), a spot's measured reflector its `SpotLightGeometry::hullSpectrum`
(`compileSpot`). A table that nothing holds any more (no channel of the objects' materials, nor the ambient light or the
background) frees its index for the next new one (`holdSpectra`: an edit in place replaces a table, so a curve dragged
in the explorer takes two indices in turn); a rebuild starts them anew. A rebuild gives each object its pass index
(`pass_index.h`: 1 + the model object's index, `LightPassIndexFlag` with the light's index for a glowing object), which
the render writes per pixel, so the UI picks the model's object or light a pixel shows. `objectInfos()` and
`lightInfos()` publish what the scene knows of the objects and the lights' glowing objects (`CompiledObjectInfo`: faces,
bounds, a mesh's KD-tree nodes and depth, its file's materials as the file describes them and the cutouts and normal
maps its mesh took from each, `meshMaps`, a spot's loaded gobo), under a mutex for any thread.

## Tests

`tests/scenemodel.native-test`: color conversions, measured spectra (tables, files, their compilation as reflectances
and light) and emissions, light compilation (units, power kept on resize), form compilation
(sizes, parameters), the camera's view matrix (the start camera, round trips), material types, reading, writing and
round trips (also of every file in `data/scenes`), the compiler's rebuilds and in-place updates (lights, placements,
materials), its scattering groups, its pass indices and the glowing objects' bounds. `scene_schema_test` validates with
jsoncons (vcpkg, a
test-only dependency): `scene.schema.json` against the draft 2020-12 meta-schema, every scene file and the writer's
output against the schema, and that what the reader rejects the schema rejects too.
