[![Quality Gate Status](https://sonarcloud.io/api/project_badges/measure?project=edu.schwabe.raytracer&metric=alert_status)](https://sonarcloud.io/dashboard?id=edu.schwabe.raytracer)
[![Coverage](https://sonarcloud.io/api/project_badges/measure?project=edu.schwabe.raytracer&metric=coverage)](https://sonarcloud.io/dashboard?id=edu.schwabe.raytracer)
[![Lines of Code](https://sonarcloud.io/api/project_badges/measure?project=edu.schwabe.raytracer&metric=ncloc)](https://sonarcloud.io/dashboard?id=edu.schwabe.raytracer)

# edu.schwabe.raytracer

A spectral ray tracer in C++23, vectorized by hand with SSE 4.2, AVX2 and FMA intrinsics. It renders with hero
wavelengths, GGX microfacet materials, light through glass, thin films, wax and fog, soft shadows of area lights,
diffuse interreflection and a denoiser, and shows the image in an interactive Windows UI (Win32 + OpenGL + Dear ImGui).
Private hobby and learning project, licensed under Creative Commons CC-BY-NC-SA.

<table>
  <tr>
    <td width="50%" valign="top">
      <img src="./docs/screenshots/space-station.png" alt="Space Station" width="100%"><br>
      <b>Space Station</b> (<code>space-station</code>): a corridor above the Earth's night side, with nobody in it.
      The low sun falls hard through the window, whose glass has a film against reflections; outside, the station's
      wing, the cities' lights and the planet's air, a shell of blue fog. Three skylights and a window in the other
      wall look out on the stars, a galaxy's band that a seed generates. Most of the lamps are off, a red beacon in a
      mirrored hull and an alarm lamp light the haze at the far end, a screen lights the wall with its image, and
      beside an open panel a wrench and drops of water drift. Behind its hatches lie a control room, whose wall display
      shows from here, a laboratory and a storage room. Rendered at 1024 x 1024 with 3 x 3 samples per pixel, more
      where the pixels are noisy.
    </td>
    <td width="50%" valign="top">
      <img src="./docs/screenshots/halloween.png" alt="Halloween" width="100%"><br>
      <b>Halloween</b> (<code>halloween</code>): the Cornell box at night. A china bunny sits on a thin pedestal,
      bound in polished chains with a padlock and a ball, its shadow on a tombstone. Its light comes from narrow spots,
      a neon sign, candles, a lantern, a jack-o'-lantern lit from inside and a glowing brew; a projector paints the
      moon and the shadow of a bat on the wall. The beams show in a thin haze, mist lies over the floor and steam rises
      from the cauldron. Rendered at 1024 x 1024 with 3 x 3 samples per pixel, more where the pixels are noisy.
    </td>
  </tr>
</table>

<table>
  <tr>
    <td width="33%" valign="top">
      <img src="./docs/screenshots/studio.png" alt="Studio" width="100%"><br>
      <b>Studio</b> (<code>studio</code>): an amber glass dragon, a gold bunny, a chrome sphere on a marble
      pedestal and a diamond on black lacquer, lit by two softboxes
    </td>
    <td width="33%" valign="top">
      <img src="./docs/screenshots/cornell-box.png" alt="Cornell box" width="100%"><br>
      <b>Cornell box</b>: lit only by the box light in the ceiling, the glowing front wall the camera looks
      through (Goral et al. 1984) and the light the walls throw back; mirror and rough mirror spheres, a glass
      teapot
    </td>
    <td width="33%" valign="top">
      <img src="./docs/screenshots/interior.png" alt="Interior" width="100%"><br>
      <b>Interior</b> (<code>interior</code>): a dark living room in the woods, lit by a hazy sky through its
      glass front, an open fire, a floor lamp and downlights; weathered boards, black marble and leather sofas,
      armchairs and potted plants as textured models, and a forest that a seed generates, with the trunks a
      storm left lying
    </td>
  </tr>
</table>

## Gallery

A selection of the predefined scenes, rendered at 512 x 512 with `--full-render` (3 x 3 samples per pixel, more where
the pixels are noisy).

<table>
  <tr>
    <td width="33%" valign="top">
      <img src="./docs/screenshots/forms.png" alt="Forms" width="100%"><br>
      <b>Forms</b> (<code>forms</code>): every form type (spheres, boxes, cylinders, cones, capsules, rings,
      their rounded variants, prisms, a wedge, an octahedron, quartic surfaces, a vase turned on a lathe,
      meshes, planes) and CSG (a glass lens, a death star, a box with a hole, a cut sphere, a box without 27
      overlapping spheres, a bunny with a tunnel), each next to a twin whose color is its surface normal
    </td>
    <td width="33%" valign="top">
      <img src="./docs/screenshots/meshes.png" alt="Meshes" width="100%"><br>
      <b>Meshes</b> (<code>meshes</code>): 33 meshes of <code>data/meshes</code> in clay, under two directional
      lights
    </td>
    <td width="33%" valign="top">
      <img src="./docs/screenshots/procedural.png" alt="Procedural" width="100%"><br>
      <b>Procedural</b> (<code>procedural</code>): a city at night that a seed generates: streets, blocks and
      parks, houses, flats and towers by a few rules, windows lit by chance, cars and signs in a haze; with
      10000 objects and 628 point lights also the stress test
    </td>
  </tr>
  <tr>
    <td width="33%" valign="top">
      <img src="./docs/screenshots/materials.png" alt="Materials &amp; Noise" width="100%"><br>
      <b>Materials &amp; Noise</b> (<code>materials</code>): metal roughness from mirror to matte, every refraction
      index, plastics, gold, copper, tinted glass; Perlin and Simplex noise by octaves; subsurface scattering in
      marble, jade, wax, skin and milk; measured silver, aluminium, gold, copper and iron; bumps from noise on stone
      and on gold, and channels in layers by height, slope and patches
    </td>
    <td width="33%" valign="top">
      <img src="./docs/screenshots/textures.png" alt="Textures" width="100%"><br>
      <b>Textures</b> (<code>textures</code>): what an image does to a surface, six pairs of the same object:
      the Earth's map decoded from sRGB and taken as linear, a map as roughness, a transformed checker, a tinted
      marble, a normal map, a leaf cut out by its opacity; under ESO's all-sky photo of Paranal
    </td>
    <td width="33%" valign="top">
      <img src="./docs/screenshots/dispersion.png" alt="Dispersion" width="100%"><br>
      <b>Dispersion</b> (<code>dispersion</code>): white light taken apart: spots' beams through prisms of flint
      and crown glass, their spectra on screens, the floor and the walls, and a diamond, a ball and a column of
      glass under spots of their own, whose sparks of single colours land on the walls and the ceiling
    </td>
  </tr>
  <tr>
    <td width="33%" valign="top">
      <img src="./docs/screenshots/thin-films.png" alt="Thin Films" width="100%"><br>
      <b>Thin Films</b> (<code>thin-films</code>): colours by interference: a cloud of 170 soap bubbles that
      swirls up against the light of a low sun, their skins even, drained or stirred, over five ponds with oil on them
    </td>
    <td width="33%" valign="top">
      <img src="./docs/screenshots/scattering.png" alt="Scattering" width="100%"><br>
      <b>Scattering</b> (<code>scattering</code>): light through objects, a lamp behind the row: jade by a
      reflectance profile and by a random walk, slabs of wax, milk glass and a paper screen with a shadow from behind
    </td>
    <td width="33%" valign="top">
      <img src="./docs/screenshots/color-rendering.png" alt="Color Rendering" width="100%"><br>
      <b>Color Rendering</b> (<code>color-rendering</code>): the same measured colour patches under twelve lamps:
      whites of 4000 K with different spectra, sodium, mercury, neon, a green LED and laser, mixed LEDs, tungsten
      through a blue gel
    </td>
  </tr>
  <tr>
    <td width="33%" valign="top">
      <img src="./docs/screenshots/light-colors.png" alt="Light Colors" width="100%"><br>
      <b>Light Colors</b> (<code>light-colors</code>): a red, a green and a blue spot add up to yellow, magenta,
      cyan and white, and a white figure takes one of them away in each of its shadows; below, white balls under
      1900 K, illuminant A, 4000 K, D65 and 10000 K
    </td>
    <td width="33%" valign="top">
      <img src="./docs/screenshots/form-lights.png" alt="Form Lights" width="100%"><br>
      <b>Form Lights</b> (<code>form-lights</code>): a light of every form in 24 niches: bulbs, rings, panels, a
      lampshade, a mesh, a vase and CSG forms, each with what its form lights in its own way: a chess figure
      through the ring, a rod through the hole, a teapot under the shade
    </td>
    <td width="33%" valign="top">
      <img src="./docs/screenshots/neon.png" alt="Neon" width="100%"><br>
      <b>Neon</b> (<code>neon</code>): a sign of glowing capsules, a capped ring and a link over a wet floor; a
      ring lamp shows in the highlights of chrome, brushed metal, lacquer and gold
    </td>
  </tr>
  <tr>
    <td width="33%" valign="top">
      <img src="./docs/screenshots/spot-projections.png" alt="Spot Projections" width="100%"><br>
      <b>Spot Projections</b> (<code>spot-projections</code>): images from spots with gobos: a stained-glass
      rose, the moon and a kaleidoscope on the wall, a window's light across a chair, leaves out of focus, a
      slide on a ball, and the rose on the floor, sharp all over through a tilted lens
    </td>
    <td width="33%" valign="top">
      <img src="./docs/screenshots/outdoors.png" alt="Outdoors" width="100%"><br>
      <b>Outdoors</b> (<code>outdoors</code>): a terrace above the sea late on a September afternoon, lit by a
      physical sky and its sun alone; the time, the day and the place set the sun, and the sundial tells the
      hour; the young tree's leaves reflect and let through what measured leaves do, with a sheen
    </td>
    <td width="33%" valign="top">
      <img src="./docs/screenshots/fog-shapes.png" alt="Fog Shapes" width="100%"><br>
      <b>Fog Shapes</b> (<code>fog-shapes</code>): fogs in the shape of solids, each with a light of its own: a
      box without a ball, a ghost with an ember inside, a ring around a beam, a cube with holes around a lamp, a
      glass ball full of smoke
    </td>
  </tr>
  <tr>
    <td width="33%" valign="top">
      <img src="./docs/screenshots/alien-sky.png" alt="Alien Sky" width="100%"><br>
      <b>Alien Sky</b> (<code>alien-sky</code>): dusk on the moon of a ringed giant, two suns going down between
      eroded hills, clouds lit from below, and standing stones in a lake that a breath of wind ripples; orbits,
      the day and the time put them all where they are
    </td>
    <td width="33%" valign="top">
      <img src="./docs/screenshots/lens.png" alt="Lens" width="100%"><br>
      <b>Lens</b> (<code>lens</code>): a gold bunny among fairy lights through an f/4 lens of six blades: the
      lanterns behind it blur into discs of the opening's shape, and the lamps in focus have the six rays that
      the blades' edges bend their light into
    </td>
    <td width="33%" valign="top">
      <img src="./docs/screenshots/portrait.png" alt="Portrait" width="100%"><br>
      <b>Portrait</b> (<code>portrait</code>): a glazed dragon's head through a portrait lens at f/2.8; its
      wings and body leave the frame, and the bright room behind it, a shelf of books and vases with a string of
      lamps, an armchair and plants, is a blur
    </td>
  </tr>
</table>

## Other sensors

The same scenes as devices see them that take the eye's place, and three scenes made for them (the bottom row).
Rendered as the gallery is, the thermal images denoised.

<table>
  <tr>
    <td width="33%" valign="top">
      <img src="./docs/screenshots/halloween-night-vision.png" alt="Halloween, night vision" width="100%"><br>
      <b>Halloween, night vision</b> (<code>halloween</code>, <code>--sensor=intensifier-3</code>): candles, the
      neon sign and the spots' beams in one colour; the ghost, half transparent and without its teal, nearly
      vanishes before the coffin
    </td>
    <td width="33%" valign="top">
      <img src="./docs/screenshots/halloween-thermal.png" alt="Halloween, heat" width="100%"><br>
      <b>Halloween, heat</b> (<code>--sensor=thermal</code>, 19 to 30 °C): the flames, and what they warm: the
      cauldron, the pedestal, the wall beside the lantern; the neon sign gives light but hardly any heat
    </td>
    <td width="33%" valign="top">
      <img src="./docs/screenshots/outdoors-thermal.png" alt="Outdoors, heat" width="100%"><br>
      <b>Outdoors, heat</b> (<code>outdoors</code>, <code>--sensor=thermal</code>): what the afternoon sun has
      warmed, and the cool shadows of the balustrade and the plants; polished gold mirrors the cold sky
    </td>
  </tr>
  <tr>
    <td width="33%" valign="top">
      <img src="./docs/screenshots/procedural-night-vision.png" alt="City, night vision" width="100%"><br>
      <b>Procedural, night vision</b> (<code>procedural</code>, <code>--sensor=intensifier-3</code>): the lit
      windows and the street lamps' glow in the haze
    </td>
    <td width="33%" valign="top">
      <img src="./docs/screenshots/procedural-thermal.png" alt="City, heat" width="100%"><br>
      <b>Procedural, heat</b> (<code>--sensor=thermal</code>): the same view without its lit windows; the street
      lamps warm the walls and the streets below them
    </td>
    <td width="33%" valign="top">
      <img src="./docs/screenshots/space-station-thermal.png" alt="Space Station, heat" width="100%"><br>
      <b>Space Station, heat</b> (<code>space-station</code>, <code>--sensor=thermal</code>): 19 to 23 °C: the patch
      of sunlight on the panels, the window's metal frame, which leads heat out and is cooler than the walls, and no
      Earth behind the pane: glass is opaque to heat
    </td>
  </tr>
  <tr>
    <td width="33%" valign="top">
      <img src="./docs/screenshots/night-yard.png" alt="Night Yard" width="100%"><br>
      <b>Night Yard</b> (<code>night-yard</code>): through an image intensifier's round window, lit by an
      infrared lamp that the eye doesn't see; someone in black fleece crouches by the fence
    </td>
    <td width="33%" valign="top">
      <img src="./docs/screenshots/infrared-garden.png" alt="Infrared Garden" width="100%"><br>
      <b>Infrared Garden</b> (<code>infrared-garden</code>): in colour infrared living leaves and grass are red,
      a plastic fern isn't
    </td>
    <td width="33%" valign="top">
      <img src="./docs/screenshots/thermal-kitchen.png" alt="Thermal Kitchen" width="100%"><br>
      <b>Thermal Kitchen</b> (<code>thermal-kitchen</code>): the pipes of the floor heating, a hand's print on
      the wall, hot tea and ice water; polished steel mirrors the cook's warm back
    </td>
  </tr>
</table>

## Features

### Light transport

* **Spectral rendering** with hero wavelengths (Wilkie et al. 2014): RGB colours are upsampled to Jakob and Hanika's
  sigmoid spectra (2019), surfaces and lights can take measured spectra; lights can be blackbodies, the CIE's
  illuminants, fluorescent and LED lamps, the lines of sodium, mercury and neon, or lasers; the spectrum is converted to
  XYZ, sRGB and tone-mapped by AgX
* **Microfacet materials**: GGX highlights and glossy reflections, importance-sampled by the visible normals (Heitz
  2018); rough refraction (Walter et al. 2007); exact Fresnel equations for dielectrics, Schlick's for conductors, with
  an edge term for metals by their measured refraction indices (F82-tint, Kutz et al. 2021); compensation of the
  multiple scattering between microfacets (Turquin 2019); a diffuse base coupled to the specular lobe above it (Kelemen
  and Szirmay-Kalos 2001); Beer-Lambert absorption in transparent media, also of glass within glass (a liquid in
  its glass, ice in a drink, a bubble in water: each surface by the indices of its two sides)
* **Dispersion and thin films**: glass refracts each wavelength by its own index (named glasses by their Sellmeier
  equations, others by an Abbe number); soap bubbles and oil on water by the interference of the light that a film's two
  sides reflect
* **Scattering**: light through marble, jade, wax, skin and milk by a reflectance profile (Christensen and Burley 2015)
  or by a random walk through the object, milk glass, and thin leaves and paper that let light through
  (a leaf by what a single one reflects and what it lets through, per wavelength, with a waxy sheen where wanted)
* **Lights**: point, sphere and box lights (soft shadows; exact form factors), directional lights, and any other form as
  a light: rings, capsules, cones, round boxes, meshes (fine ones by a light tree over their facets, Conty Estevez and
  Kulla 2018), tubes along a path (neon signs); images on box, disc, tube and form lights and honeycomb grids on box,
  disc and tube lights (screens, slides, softboxes); the highlights of area lights on rough surfaces combine shadow rays
  and glossy rays by multiple importance sampling; shadows through glass
* **Spots and luminaires**: spots with a shutter, a lens, barn doors, a honeycomb, gobos, colour gels and a mirrored
  hull, their beam's soft edge from the sizes of these parts; photometric lights by their IES files, as points or with
  the size of their luminous opening
* **Global illumination**: one bounce of diffuse interreflection by cosine-weighted rays, interpolated from an
  irradiance cache (Ward et al. 1988, with a neighbour clamping after Křivánek et al. 2006), and many-light sampling at
  the bounce; caustics by photons (Jensen 1996): the focus under a glass ball, the patches that mirrors throw, a prism's
  rainbow
* **A camera with a lens**: depth of field by rays through the opening (f-number, focus distance, sensor width and
  blades; focus by a click on what should be sharp), and the light that the opening's edge bends: rays around bright
  lights, as many as the blades or twice as many, as strong as the opening and the sensor make them
* **Clean images fast**: adaptive sampling of noisy pixels, and an edge-avoiding à-trous denoiser (Dammertz et al.
  2010, with SVGF's edge-stopping weights) guided by normals, depths and albedos for the interactive previews

### Performance

* **`vectorization`**: a SIMD library of its own over SSE 4.2, AVX, AVX2 and FMA (`v_f32_4`, `v_f32_8`, `v_i32_8`,
  `m_f32_4x4`, …), with an SSE 4.2 fallback for every AVX2 path, and the same API in double precision
* **KD-trees** built by the surface area heuristic (sweep-based), stored as flat arrays and traversed eight children
  at a time: one SIMD test covers three tree levels, for the scene and for each mesh
* **Triangle tests** by Havel and Herout's method, in the mesh leaves for eight facets at once
* **OpenMP** over image tiles, each to the next free thread; rendering runs on a background thread, so the UI stays
  responsive, with fast previews while the camera moves; renders that take longer show their tiles while they run

### Invisible light

* **Sensors** in the eye's place, in false colours: silicon cameras behind infrared and ultraviolet filters, colour
  infrared film, the image intensifiers of night vision; an infrared illuminator that the eye doesn't see lights their
  images; foliage, fabrics and stone by measured spectra up to 1100 nm
* **Their devices' look**, by what data sheets tell: a night vision tube's flicker of single photons, its halos around
  lamps and its round image, a thermal camera's pixels and noise
* **A thermal camera** (8 to 14 µm): objects glow by their temperature and emissivity, polished metal mirrors the heat
  around it, glass is opaque; the sun and the lamps warm what absorbs their light, lamps warm themselves by their lumens
  per watt, wind and a clear sky cool; stone keeps the day's warmth and blurs the shadows on it, metal evens its heat
  out, by the conductivity and heat capacity of what things are made of; temperature maps, palettes over a range of
  temperatures, and the temperature under the cursor

### Geometry and shaders

* Forms: sphere, box, plane, disc, cylinder, cone, capsule, round cone, round box, rounded cylinder, torus, capped
  torus, link, pyramid, prisms, wedge, octahedron, quartic sphere, Goursat's surface and lathes (a profile turned around
  an axis: vases, glasses), intersected analytically, and triangle meshes (OFF files, and OBJ and glTF files with their
  texture coordinates, normals and materials), each with its texture mapping
* Landscapes that a seed generates when the scene loads: hills from noise, valleys that rivers cut into them while they
  rise (Cordonnier et al. 2016), with level clearings for the objects that stand on them, and cellars, tunnels and
  pits cut out of them
* Trees, bushes, ferns and grass that a seed grows (Weber and Penn 1995), on their own or as a forest over a landscape:
  by density, distance, height and slope, beside its clearings; dead ones in every stage of decay, crowns that a drought
  dries out from the top, and a storm that breaks trees or tears them out with their roots, by the wind, their shape and
  their ground (Peytavie et al. 2024), in swathes from the wood's edges and gaps on; they leave pits in the ground, and
  moss and bracket fungi grow on them with the years
* Constructive solid geometry: the union, intersection or difference of two solids, each placed on its own, nested
  (a lens, a death star, a box with a hole), exact like the forms: the ray's spans inside the operands merged
* Eleven material channels per object (diffusion, reflectance, specular, roughness, transmittance, refraction index,
  emittance, subsurface scattering, translucency, a film's thickness, metalness), each driven by a shader: constants,
  PPM, PNG, JPEG and HDR textures, Perlin and Simplex fractal noise, surface normals, and combinations of them; OBJ and
  glTF files bring normal maps and cutouts (leaves as cards)
* Textures, normal maps, cutouts and environments filtered over what each ray stands for (ray cones, mip levels)
* Environment maps in five projections: fisheye dome, all-sky fisheye, mirror ball, angular map, latitude-longitude;
  a colour, an image or a physical sky (Hosek and Wilkie 2012) with its sun lights the scene, indoors through portals in
  the windows (Bitterli et al. 2015's rectified coordinates)
* Skies from causes and seeds: suns by their temperature, moons and planets with generated surfaces, phases, rings and
  eclipses by their orbits, stars as many and as bright as the Earth's sky has, twilight and the air's own glow at
  night, clouds (cirrus, altocumulus,
  stratocumulus, cumulus, thunderstorms) that glow after sunset, rain and snow, and cast their shadows on the land, from
  below, above or inside; with air, whose haze the hills fade into, or without
* Water with the waves that a wind raises on it, by its speed and the way it has blown, from the swell of the open sea
  to the ripples on a pond: a surface with sharp crests and wide troughs, whitecaps in a strong wind, and the net of
  light on a pool's floor, from above or with the camera under water
* Fog: haze, ground mist with wisps, steam in a box, an ellipsoid or any solid form (CSG forms, closed meshes), in which
  every light's beam, halo and shadows show, the halos of glowing objects too, and whose light falls on the surfaces
  around it (single scattering, sampled by Kulla and Fajardo 2012's equi-angular distances)

## Getting started

### Prerequisites

* Windows 10/11 on an x64 CPU with AVX2
* Visual Studio with the C++ desktop workload (MSVC or clang-cl; developed with Visual Studio 2026)
* CMake 4.0 or newer and Ninja (both come with Visual Studio)
* [vcpkg](https://vcpkg.io/en/getting-started): set `VCPKG_DIR` to the directory containing `vcpkg.exe` and add it to
  `PATH`. vcpkg installs GLEW, Dear ImGui, Boost.JSON, jsoncons and TinyEXR (declared in `vcpkg.json`)

### Data

The scenes, meshes and textures are in `data/`, the folder the app runs in. See [data/README.md](./data/README.md).

### Build

From a Visual Studio developer shell (`vcvars64.bat`):

```bash
cmake --preset release
cmake --build --preset release
```

| Preset           | Compiler | Build directory        |                              |
|------------------|----------|------------------------|------------------------------|
| `debug`          | MSVC     | `build-debug`          |                              |
| `release`        | MSVC     | `build-release`        |                              |
| `clang-release`  | clang-cl | `build-clang-release`  | the same images as `release` |
| `high-precision` | MSVC     | `build-high-precision` | in double precision          |

Visual Studio and CLion open the folder as a CMake project and read the presets.

### Run

The executable needs `data/` as its working directory:

```bash
cd data
../build-release/sources/raytracerui/raytracerui.exe --scene=halloween
```

| Option                                                                 | Effect                                                                                                                           |
|------------------------------------------------------------------------|----------------------------------------------------------------------------------------------------------------------------------|
| `--scene=<id>`                                                         | start with a scene: `cornell-box` (default), `interior`, `halloween`, `outdoors`, `forms`, `materials`, `light-colors`, ... (all of them in the scene dropdown), or a scene file `<path>.json` |
| `--sensor=<name>`                                                      | see it with another sensor: `infrared`, `color-infrared`, `intensifier-3`, `ultraviolet`, `thermal`, ... or `observer`, the eye  |
| `--full-render`                                                        | render the first image in full quality instead of as a fast preview                                                              |
| `--exit-after-render`                                                  | render without a window, save `ray-traced.png` and exit                                                                          |
| `--save-hdr=<file>`, `--save-spectral=<file>.exr`                      | save the first image also before the tone mapping (`.pfm`, `.hdr` or `.exr`), or its spectra                                     |
| `--exposure=<stops>`                                                   | brighten or darken the image                                                                                                     |
| `--super-sampling=<n>`                                                 | (n+1) x (n+1) samples per pixel                                                                                                  |
| `--glossy-samples=0 --area-light-rays=0 --diffuse-samples=0`           | classic Whitted ray tracing: mirror reflections, hard shadows, no interreflection (much faster)                                  |
| `--denoise=<0\|1>`, `--irradiance-caching=<0\|1>`, `--texture-filtering=<0\|1>`, `--seed=<n>` | switch the previews' denoiser, the irradiance cache or the textures' filtering, or pick another sample pattern |

The gallery's images come from `raytracerui.exe --scene=<id> --full-render --exit-after-render`.
[sources/raytracerui/CLAUDE.md](./sources/raytracerui/CLAUDE.md) lists every option.

### Test

The tests are MS CppUnitTest DLLs, run by Visual Studio's Test Explorer or `vstest.console.exe`:

```bash
vstest.console.exe build-release/tests/vectorization.native-test/vectorization.native-test.dll
vstest.console.exe build-release/tests/primitives.native-test/primitives.native-test.dll
vstest.console.exe build-release/tests/shading.native-test/shading.native-test.dll
vstest.console.exe build-release/tests/raytracing.native-test/raytracing.native-test.dll
vstest.console.exe build-release/tests/scenemodel.native-test/scenemodel.native-test.dll
vstest.console.exe build-release/tests/raytracerui.native-test/raytracerui.native-test.dll
```

## UI

Most parameters are exposed in ImGui panels. Toggle them with the function keys:

* **F1** — Controls reference
* **F2** — Metrics (timing, MRays/s, ray statistics, KD-tree info)
* **F3** — Configuration: sampling (trace depth, glossy, area light and diffuse rays, many-light picks, glossy clamp,
  super-sampling, adaptive rounds and threshold, denoising, irradiance caching), tile size, exposure, scene,
  culling, KD-tree balancers, fast preview, display mode (image / timing map / depth map / spectral image), field of
  view, interaction mode, *Full Render*, *Save As* PNG, BMP, PFM, HDR and OpenEXR (a spectral one too)
* **F4** — Log
* **F5** — Scene explorer: the scene's camera (with its lens), background, ambient light, fog, lights and objects, all edited live.
  Lights: position or direction, colour picked in sRGB, linear sRGB, XYZ, xyY, HSV, as a blackbody temperature, a CIE
  illuminant, a lamp, a narrow band or a measured spectrum, brightness, size, rotation, glowing faces, and what its type
  brings (a spot's lens and gobo, an image, an IES profile). Objects: form (mesh files of `data/meshes`), placement,
  material type and parameters, channel overrides (constants, textures of `data/textures`, noise, normals, products) and
  texture transform. *Add light*, *Add object* (in the middle of the view), *Duplicate*, *Delete*; *Use current view*
  stores the view as the scene's camera; *Open*, *Reload* and *Save* scene files (`data/scenes/*.json`). Object and
  Light mode drag what it selects (Object mode a fog too)

### Mouse and movement

* **W / A / S / D** — move forward / left / back / right
* **Space / C** — move up / down
* **Right-mouse drag** — depends on interaction mode (set in F3 or via `1`/`2`/`3`):
    * `1` Camera — rotate view
    * `2` Object — translate the object or fog selected in the scene explorer (F5), else the last object, on Z
    * `3` Light — translate the selected light, else the last one, on Z, with its glowing sphere or box
* **Left click** (Object and Light mode, which outline what there is to pick) — select the object, fog or light under
  the cursor
* **Left-mouse drag** (Object mode only) — scale the selected object or fog, else the last object

### Keyboard shortcuts

* **Enter** — full-quality render (bypasses fast preview)
* **R** — reset the camera to the scene's (opening a scene moves the view there too)
* **T** — toggle fast preview
* **E** — cycle display mode (image / timing map / depth map / spectral image)
* **Q** — cycle culling orientation (back / none / front)
* **J / K** — decrease / increase super-sampling factor
* **G / H** — halve / double the tile size

The first rendered frame is auto-saved to `ray-traced.png` in the working directory.

## Reducing noise

Soft shadows, glossy reflections and the light between surfaces come from a limited number of rays. Where these rarely
find what lights a surface, the image gets grainy or blotchy. Fix the scene first: that helps far more than extra rays.

### 1. Fix the scene (F5)

| What you see | What to do |
|---|---|
| Blotchy walls in a room lit through its windows | Give the background a portal per opening: *Portals* > *Add portal*, moved onto the window, as large as it, facing into the room. In Light mode (`3`) a selected portal shows a line to the side it faces; one that faces outwards does nothing. An image and a sky take portals at once, a colour after ticking *Environment light* |
| Specks around a small glowing object, or it hardly lights anything | Make it a light: an emissive material is found by chance alone. Sphere, box, disc, tube and form lights (any form but the plane, meshes too) get shadow rays of their own and show the glowing object as well |
| Grain in a material that scatters light (wax, skin, milk) | Use the reflectance profile as its scattering method instead of the random walk, unless light has to pass through the object |

### 2. Add rays where the noise is (F3)

Half the noise takes about four times the rays, so raise the one setting that matters:

| Where the noise is | Setting | Option |
|---|---|---|
| Diffuse surfaces lit by other surfaces, corners | *Diffuse Rays* | `--diffuse-samples=<n>` |
| Soft shadows, light from a sky or an image | *Area Light Rays* | `--area-light-rays=<n>` |
| Rough metal and plastic, frosted glass | *Glossy Rays* | `--glossy-samples=<n>` |
| Light focused by glass, thrown by mirrors | *Caustic Photons* | `--caustic-photons=<n>` |
| Beams and halos in fog | *Fog Points* | `--fog-samples=<n>` |
| What a lens blurs | *DoF Primary Rays* | `--dof-primary-rays=<n>` |
| Wax, skin, milk | *Subsurface Points* | `--subsurface-samples=<n>` |
| Scenes with very many point lights | *Many-Light Picks* | `--many-light-samples=<n>` |
| Heat between surfaces that mirror it (thermal camera) | *Heat Bounces* | `--heat-bounces=<n>` |
| Everywhere, jagged edges too | *Super Sampling*, or a full render (**Enter**) | `--super-sampling=<n>`, `--full-render` |

Full renders also give noisy pixels more samples (*Adaptive Rounds*, *Adaptive Threshold*).

### 3. Smooth what is left (F3)

* *Denoise Previews* is on, *Denoise Full Renders* is off: it takes fine detail out of glossy reflections. Turn it on
  for scenes that are mostly matte.
* *Glossy Clamp* limits single very bright rays. Lower it against bright specks; the image loses light with them. If a
  scene looks too dark, compare it with 0 (no limit): a large difference means that the rays rarely find a light, so go
  back to step 1.
* *Regularize Paths* (on) hides the lights from mirrors and glass that a rough surface reflects: less glitter, but
  that light goes missing.

### What it brings

A room with one window under a plain sky colour, as a preview of 512 x 512. The noise is how far two renders with
different sample patterns differ, in 8-bit steps:

| Room | Noise | CPU time |
|---|---|---|
| the colour alone | 4.0 | 3 s |
| *Environment light* without a portal | 6.3 | 5 s |
| *Environment light* with a portal | 1.3 | 8 s |
| the same, *Area Light Rays* 32 to 64 | 1.2 | 10 s |
| the same, *Diffuse Rays* 32 to 64 | 1.0 | 12 s |
| the same, *Super Sampling* 1 (2 x 2) | 0.7 | 36 s |
| the same, full render (3 x 3), not denoised | 0.9 | 61 s |
| the same, full render, denoised | 0.6 | 62 s |

To see the noise of your own scene, render it with two patterns and flip between the images; `--denoise=0` shows what
the denoiser hides:

```bash
../build-release/sources/raytracerui/raytracerui.exe --scene=<id> --exit-after-render --seed=0
../build-release/sources/raytracerui/raytracerui.exe --scene=<id> --exit-after-render --seed=1
```

Both write `ray-traced.png`, so copy the first one before the second run.

## System overview

Nine targets in a layered dependency chain:

* **logging** — thread-safe logger with lazy message evaluation and a worker thread; backs the F4 log panel
* **vectorization** — the SIMD wrapper library (see Performance). Vectorized exp/log come from `sse_mathfun.h` /
  `avx_mathfun.h` (see Credits)
* **primitives** — ray-casting types with SIMD intersection tests: Ray, AABB, BoundingSphere, Facet, SplittingPlane,
  the eight-facet block test, and the analytic forms' parameters with their closed-form tests
* **shading** — the BSDF math that doesn't depend on the wavelength: GGX terms and sampling, Fresnel's equations,
  Lambert sampling, the subsurface profile, sample sequences
* **raytracing** — scenes, forms, KD-trees (several balancers and traversers), shading, lights, the spectral pipeline,
  irradiance cache, denoiser and PNG export via the Windows Imaging Component
* **scenemodel** — the scene as the user sees it (named lights and objects, colours as picked, brightness), JSON scene
  files (Boost.JSON) and the compiler that turns it into the raytracer's scene
* **raytracerui-core** — the Win32 + OpenGL frontend with the Dear ImGui overlay, the scene session and explorer and
  the predefined scenes, as a static library (its tests link it)
* **raytracerui** — the executable: its entry point and command line
* **benchmarks** — RDTSC micro-benchmarks of the intersection tests and of mesh traversal

Rendering runs on a background `std::jthread`; the UI thread triggers renders without blocking and receives
completion via `WM_RENDER_COMPLETE`. Scene mutations (e.g. KD-tree rebuilds) are serialized with rendering through an
enqueue-work pattern.

## Credits

Project scaffold: [The C++ CMake Project Template](https://github.com/cginternals/cmake-init).

Vectorized exp/log via [sse_mathfun.h](http://gruntthepeon.free.fr/ssemath/) and
[avx_mathfun.h](http://software-lisc.fbk.eu/avx_mathfun/).

The vectorization library generates constants in registers instead of loading them from memory after Agner Fog's
[optimization manuals](https://www.agner.org/optimize/) ("Optimizing subroutines in assembly language", section
"Generating constants").

UI overlay via [Dear ImGui](https://github.com/ocornut/imgui).

The Textures scene's environment is the all-sky photo
[Bright night at Paranal](https://www.eso.org/public/images/potw1352a/), credit: ESO/G. Brammer, under
[CC BY 4.0](https://creativecommons.org/licenses/by/4.0/) (converted and scaled down).

The bunny and dragon meshes come from the
[Stanford 3D Scanning Repository](https://graphics.stanford.edu/data/3Dscanrep/) of the Stanford Computer Graphics
Laboratory (not for commercial use without its permission).

The light probes of St. Peter's Basilica and the Uffizi Gallery are Paul Debevec's, from his
[Light Probe Image Gallery](https://www.pauldebevec.com/Probes/).

The Interior scene's furniture and potted plants and the Sensors scenes' firs, ferns and shrubs are models of
[Poly Haven](https://polyhaven.com/models) (CC0):
Sofa 02 by Kirill Sannikov, Modern Arm Chair 01 by Vibrant Nordic, Ottoman 01 by Caspian Fortune, Throw Pillows 01 by
Serhii Khromov, Side Table 01 and Ceramic Vase 03 by James Ray Cock, Brass Vase 02 by Rico Cilliers, Pachira Aquatica
01, Fir Sapling, Fern 02 and Pine Sapling Small by Rob Tuytel and Rico Cilliers, Potted Plant 02 and Shrub 02 by Rico
Cilliers.

The Space Station scene's planet is NASA's: Blue Marble Next Generation (July 2004) by day and Black Marble (2016) by
night, images by the NASA Earth Observatory, with clouds of `tools/make_station_textures.py`'s own. The station itself,
its rooms and all their images are generated by the scripts in `tools/` (`make_station_*.py`, `station_*.py`).

The measured spectra are data of the International Commission on Illumination (CIE), under
[CC BY-SA 4.0](https://creativecommons.org/licenses/by-sa/4.0/): the test colour samples of CIE 13.3:1995
([DOI 10.25039/CIE.DS.wuiuu9cz](https://doi.org/10.25039/CIE.DS.wuiuu9cz)), the daylight illuminants D50
([DOI 10.25039/CIE.DS.etgmuqt5](https://doi.org/10.25039/CIE.DS.etgmuqt5)), D55
([DOI 10.25039/CIE.DS.qewfb3kp](https://doi.org/10.25039/CIE.DS.qewfb3kp)) and D75
([DOI 10.25039/CIE.DS.9fvcmrk4](https://doi.org/10.25039/CIE.DS.9fvcmrk4)), and the lamps of CIE 015:2018.

The reflectances beyond the visible (`data/spectra/usgs-*.csv`) are from the [USGS Spectral Library Version
7](https://doi.org/10.3133/ds1035) (Kokaly et al. 2017, public domain), skin's (`nist-skin*.csv`) from NIST's [Reference
Data Set of Human Skin Reflectance](https://doi.org/10.18434/M38597) (Cooksey, Allen and Tsai 2017), water's
transmittance (`water-1m.csv`) from Segelstein's index (1981) as [refractiveindex.info](https://refractiveindex.info)
has it (CC0). What single leaves reflect and let through (`leaf-*.csv`) is computed with the leaf model PROSPECT-D
(Féret, Gitelson, Noble and Jacquemoud 2017) and the coefficients of the R package
[prospect](https://github.com/jbferet/prospect/tree/v1.7.0) 1.7.0 (MIT, © Jean-Baptiste Féret; the brown pigments by
Frédéric Baret). The sun, the sky and the moonlight beyond the visible follow the reference spectra of ASTM G173-03
(SMARTS, Gueymard 2004), the Moon's reflectance Kieffer and Stone (2005), the dark sky Patat (2003).
`built_in_sensor.cpp` names the data sheets of the sensors' responses.

The physical sky is Lukas Hosek and Alexander Wilkie's
[sky model](https://cgg.mff.cuni.cz/projects/SkylightModelling/) with its coefficients (BSD license).

The analytic forms' ray intersection tests and signed distance functions follow Inigo Quilez' articles on
[iquilezles.org](https://iquilezles.org/) ([intersectors](https://iquilezles.org/articles/intersectors/),
[distance functions](https://iquilezles.org/articles/distfunctions/)).

### Methods

The methods that the renderer implements are other people's work. The comments in the code name each one where it is
used.

**Light transport**

- Ray tracing after Whitted (1980), distribution ray tracing after Cook, Porter and Carpenter (1984)
- Depth of field by rays through a lens's opening: Cook 1986, "Stochastic Sampling in Computer Graphics"; the light
  that the opening's edge bends by its far field (Airy 1835, "On the Diffraction of an Object-glass with Circular
  Aperture"), checked against the bent rays of Freniere, Gregory and Hassler 1999, "Edge diffraction in Monte Carlo
  ray tracing"
- Hero wavelengths: Wilkie, Nawaz, Droske, Weidlich and Hanika 2014, "Hero Wavelength Spectral Sampling"
- Multiple importance sampling with the power heuristic, and what bent normals make of a photon: Veach 1997, "Robust
  Monte Carlo Methods for Light Transport Simulation"
- Irradiance cache: Ward, Rubinstein and Clear 1988, "A Ray Tracing Solution for Diffuse Interreflection"; how its
  records limit each other's reach: Křivánek et al. 2006
- Caustics by photons: Jensen 1996, "Global Illumination using Photon Maps"
- Sample sequences: Sobol's with the numbers of Joe and Kuo 2008, in Owen's scrambling by the hash of Laine and Karras
  2011 with the constants of Burley 2020, "Practical Hash-based Owen Scrambling"
- Denoiser: Dammertz et al. 2010, "Edge-Avoiding À-Trous Wavelet Transform for fast Global Illumination Filtering",
  with the edge-stopping weights of Schied et al. 2017, "Spatiotemporal Variance-Guided Filtering"
- Ratio estimator for the shadows of lights with a size: Heitz, Hill and McGuire 2018, "Combining Analytic Direct
  Illumination and Stochastic Shadows"
- Ray cones for texture filtering: Amanatides 1984, "Ray Tracing with Cones"; Akenine-Möller et al. 2021, "Improved
  Shader and Texture Level of Detail Using Ray Cones"; the footprint of a sampled direction: Colbert and Křivánek 2007,
  "GPU-Based Importance Sampling"

**Materials**

- GGX refraction and its microfacets: Walter, Marschner, Li and Torrance 2007, "Microfacet Models for Refraction through
  Rough Surfaces"; sampling the visible normals: Heitz 2018, "Sampling the GGX Distribution of Visible Normals"
- Schlick's approximation of the Fresnel reflectance; the F82 tint of metals: Kutz, Hašan and Edmondson 2021
- Multiple scattering between microfacets: Turquin 2019, "Practical multiple scattering compensation for microfacet
  models"; Kulla and Conty 2017, "Revisiting Physically Based Shading at Imageworks"
- The diffuse base under a specular lobe: Kelemen and Szirmay-Kalos 2001
- Colours as spectra: Jakob and Hanika 2019, "A Low-Dimensional Function Space for Efficient Spectral Upsampling"
- Subsurface scattering by a profile: Christensen and Burley 2015, "Approximate Reflectance Profiles for Efficient
  Subsurface Scattering"; its entry points: King et al. 2013, "BSSRDF Importance Sampling"
- Subsurface scattering by a random walk: Wrenninge et al. 2017, with Henyey and Greenstein's phase function, van de
  Hulst's inversion of the albedo and the guide of Dwivedi 1982 as Křivánek and d'Eon 2014 have it, "A
  Zero-variance-based Sampling Scheme for Monte Carlo Subsurface Scattering"
- Waves on water: the spectrum of Elfouhaily, Chapron, Katsaros and Vandemark 1997, ["A unified directional spectrum
  for long and short wind-driven waves"](https://archimer.ifremer.fr/doc/00091/20226), with the wind's drag of Wu 1982,
  held against the slopes that Cox and Munk 1954 measured in the sun's glitter and the heights of JONSWAP (Hasselmann et
  al. 1973); waves smaller than a pixel as roughness: Bruneton, Neyret and Holzschuch 2010, ["Real-time
  Realistic Ocean Lighting using Seamless Transitions from Geometry to
  BRDF"](https://evasion.inrialpes.fr/Publications/2010/BNH10); their sharp crests: Pierson 1961, Tessendorf 2001,
  "Simulating Ocean Water", and Nouguier, Guérin and Chapron 2009, ["Choppy wave" model for nonlinear gravity
  waves](https://archimer.ifremer.fr/doc/00000/6832/)
- Foam: where the waves crowd the water, Dupuy and Bruneton 2012, ["Real-time Animation and Rendering of Ocean
  Whitecaps"](https://liris.cnrs.fr/Documents/Liris-5812.pdf); how much of the sea it covers: Callaghan et al. 2008, as
  [Albert et al. 2016](https://acp.copernicus.org/articles/16/13725/2016/acp-16-13725-2016.pdf) have it; how long it
  stays: Monahan et al. 1986; its reflectance: Whitlock et al. 1982, Koepke 1984
- The net of light under waves: Yuksel and Keyser 2009, ["Fast Real-time Caustics from Height
  Fields"](https://www.cemyuksel.com/research/heightfield_caustics/fastcaustics.pdf)
- Bumps: Blinn 1978, "Simulation of Wrinkled Surfaces"; the tangents of normal maps: Mikkelsen 2008, "Simulation of
  Wrinkled Surfaces Revisited" (MikkTSpace)
- Noise: Perlin 2002, "Improving Noise", and his simplex noise; how much of a surface a level of it covers: Bowling et
  al. 2009, a logistic approximation of the normal distribution
- Tangent frames: Duff et al. 2017, "Building an Orthonormal Basis, Revisited"
- Metals' indices: Johnson and Christy 1972 and 1974, Rakić 1995; glasses: SCHOTT's data sheets; water: Daimon and
  Masumura 2007; diamond: Peter 1923
- The lines of sodium, mercury and neon: the NIST Atomic Spectra Database (Kramida, Ralchenko, Reader and NIST ASD Team)

**Lights and fog**

- Highlights of lights with a size: Karis 2013, "Real Shading in Unreal Engine 4"
- A sphere's form factor at the horizon: Snyder 1996, "Area light sources for real-time graphics"; Lagarde and de
  Rousiers 2014, "Moving Frostbite to PBR"; polygons cut by Sutherland and Hodgman's algorithm
- Many facets as one light: Conty Estevez and Kulla 2018, "Importance Sampling of Many Lights with Adaptive Tree
  Splitting"; a triangle's solid angle: Arvo 1995, "Stratified Sampling of Spherical Triangles"
- Portals: Bitterli, Novák and Jarosz 2015, "Portal-Masked Environment Map Sampling"
- Light in fog: Kulla and Fajardo 2012, "Importance Sampling Techniques for Path Tracing in Participating Media"; Talbot
  et al. 2005, "Importance Resampling for Global Illumination"; its falloff with the height: Wenzel 2006; the distance
  to the edge of a fog's shape: Rong and Tan 2006, by jump flooding
- Photometric files: Ian Ashdown's "Parsing the IESNA LM-63 photometric data file"
- View transforms: AgX by Troy Sobotka, the ACES curve as fitted by Narkowicz 2015; Bradford's chromatic adaptation

**Geometry**

- Triangles: Havel and Herout, "Yet Faster Ray-Triangle Intersection (Using SSE4)"; Möller and Trumbore 1997; the
  watertight test of Woop, Benthin and Wald 2013; shadow rays from the curved surface that a coarse mesh stands for:
  Hanika 2021, ["Hacking the Shadow Terminator"](https://jo.dreggn.org/home/2021_terminator.pdf)
- Trees over objects: Wald and Havran 2006, "On building fast kd-Trees for Ray Tracing, and on doing that in O(N log
  N)"; Wald, Boulos and Shirley 2007, "Ray Tracing Deformable Scenes Using Dynamic Bounding Volume Hierarchies"; moved
  objects: Bittner et al. 2013, "Fast Insertion-Based Optimization of Bounding Volume Hierarchies"
- Boxes: Geimer and Müller, "A Cross-Platform Framework for Interactive Ray Tracing"; turned ones: Arvo 1990,
  "Transforming Axis-Aligned Bounding Boxes"; convex solids by their planes: Haines 1991; small and distant spheres:
  Haines et al. 2019, "Precision Improvements for Ray/Sphere Intersection"
- Constructive solid geometry: Roth 1982, "Ray Casting for Modeling Solids"; many operands: Mostajabodaveh et al. 2017,
  "CSG Ray Tracing Revisited"
- The curvature of quartic surfaces: Goldman 2005, "Curvature formulas for implicit curves and surfaces"

**Sky and space**

- The sky by day: Hosek and Wilkie 2012 and 2013; under other suns: Wilkie and Hosek 2013, "Predicting Sky Dome
  Appearance on Earth-like Extrasolar Worlds"; what the air takes from stars and moons: Preetham, Shirley and Smits
  1999, Kasten and Young 1989
- Twilight: Patat, Ugolnikov and Postylyakov 2006, ["UBVRI Twilight Sky Brightness at
  ESO-Paranal"](https://arxiv.org/abs/astro-ph/0604128); how much of it has scattered once: Ougolnikov and Maslov 2002;
  the air, its haze and its ozone with the constants of Eric Bruneton's [Precomputed Atmospheric
  Scattering](https://github.com/ebruneton/precomputed_atmospheric_scattering) (2017, BSD license)
- The air's own glow: van Rhijn 1921, as Masana et al. have it in [GAMBONS](https://arxiv.org/abs/2101.01500) after
  Leinert et al. 1998; its colours: Patat 2003 and Cuby et al. 2000, with the Sun's magnitudes of Willmer 2018
- Stars: how many there are of each magnitude and colour by the [Bright Star
  Catalogue](http://tdc-www.harvard.edu/catalogs/bsc5.html) and Megill and Roach 1961, "The Integrated Starlight over
  the Sky"; their temperatures by their colours: Ballesteros 2012
- The places of suns, moons and planets: Kepler's equation; the sun's by the Astronomical Almanac
- The Moon's light: Jensen et al. 2001, ["A Physically-Based Night Sky
  Model"](https://graphics.cs.yale.edu/sites/default/files/nightsky.pdf), with Lommel and Seeliger's law and the terms
  of Hapke and Schoenberg; eclipses: Mallama 2022, ["Lunar Eclipse Phenomena: Modeled and
  Explained"](https://arxiv.org/abs/2112.08966)
- Clouds: Schneider and Vos 2015, ["The Real-time Volumetric Cloudscapes of Horizon Zero
  Dawn"](https://www.slideshare.net/guerrillagames/the-realtime-volumetric-cloudscapes-of-horizon-zero-dawn), from
  Perlin's and Worley's noises; Hillaire 2016, ["Physically Based Sky, Atmosphere and Cloud Rendering in
  Frostbite"](https://media.contentapi.ea.com/content/dam/eacom/frostbite/files/s2016_pbs_frostbite_sky_clouds.pdf)
- Rain: the drops of Marshall and Palmer 1948; how much light they take: Atlas 1953, by [Montero-Martínez and
  García-García 2025](https://scielo.org.mx/j/atm/a/PgTvDyPxczk3vbRSX37fkSq/?lang=en); how the air takes them up:
  Kessler's evaporation as Klemp and Wilhelmson 1978 have it, by [Takemi
  1999](https://www.jstage.jst.go.jp/article/jmsj1965/77/2/77_2_387/_article)

**Landscapes and trees**

- Rivers that cut into hills: Cordonnier et al. 2016, "Large Scale Terrain Generation from Tectonic Uplift and Fluvial
  Erosion", solved as by Braun and Willett 2013, "A very efficient O(n), implicit and parallel method to solve the
  stream power equation"; what methods there are: Galin et al. 2019, "A Review of Digital Terrain Modeling"
- The growth of trees, bushes and ferns: Weber and Penn 1995, "Creation and Rendering of Realistic Trees"; how a trunk's
  thickness follows from its branches': Runions, Lane and Prusinkiewicz 2007, "Modeling Trees with a Space Colonization
  Algorithm"
- Dead wood and its stages: Peytavie et al. 2024, ["DeadWood: Including Disturbance and Decay in the Depiction of
  Digital Nature"](https://people.cs.uct.ac.za/~jgain/wp-content/papercite-data/pdf/peytavie2024.pdf)
- The winds that uproot or break a tree: Seidl et al. 2014 and Hale et al. 2015 (ForestGALES, by the documentation of
  the package [fgr](https://rdrr.io/github/tom-locatelli/fgr/f/vignettes/Critical_Resistive_Moments.Rmd)); how many
  break and how large their root plates are: Krišāns et al. [2020](https://www.mdpi.com/1999-4907/11/11/1143) and
  [2022](https://www.mdpi.com/2071-1050/14/12/7332); how a wood shelters its trees from the wind, less at its edges and
  behind gaps: Gardiner, Peltola and Kellomäki 2000 and Hale et al. 2015, by the source of
  [fgr](https://rdrr.io/github/tom-locatelli/fgr/src/R/edge_gap_factor.R)
- The pits and mounds of uprooted trees: Norman, Schaetzl and Small 1995, "Effects of slope angle on mass movement by
  tree uprooting", with what they take from Denny and Goodlett 1956
- Crowns that dry out from the top: the [Pacific Northwest Plant Disease Management
  Handbook](https://pnwhandbooks.org/plantdisease/host-disease/fir-true-abies-spp-drought-injury) on drought injury

**Sensors and heat**

- Infrared thermography: Minkina and Dudzik 2009, "Infrared Thermography"; metals in the infrared: Hagen and Rubens
  1903; rough mirrors: Bennett and Porteus 1961; droplets: van de Hulst's anomalous diffraction with the index of water
  by Hale and Querry 1973
- Heat in what things are made of: Carslaw and Jaeger 1959, "Conduction of Heat in Solids"; what the air takes: Walton
  1983, as EnergyPlus has it; the plumes of warm air: Morton, Taylor and Turner 1956, and Heskestad 1984
- Clouds in the infrared: Garnier et al. 2015, ["Lidar multiple scattering factors inferred from CALIPSO lidar and IIR
  retrievals of semi-transparent cirrus cloud optical depths over
  oceans"](https://amt.copernicus.org/articles/8/2759/2015/), and Shaw and Nugent 2013, ["Physics principles in
  radiometric infrared imaging of clouds in the
  atmosphere"](https://www.montana.edu/jshaw/documents/Physics_IRCloudImaging_EJP2013.pdf); the air's temperature and
  water vapour by the height: ITU-R P.835
- The Moon's heat and how its ground keeps it: Hayne et al. 2017, "Global Regolith Thermophysical Properties of the Moon
  from the Diviner Lunar Radiometer Experiment"
- The cold of space: Fixsen 2009, "The Temperature of the Cosmic Microwave Background"
- Image intensifiers' noise and halos: Chrzanowski et al. 2026, "Accuracy of measurement of signal-to-noise ratio of
  image intensifier tubes"; normally distributed numbers: Box and Muller 1958
- Spectral images as OpenEXR files: Fichet, Pacanowski and Wilkie 2021, "An OpenEXR Layout for Spectral Images"
