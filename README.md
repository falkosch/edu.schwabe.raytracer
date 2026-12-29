[![Quality Gate Status](https://sonarcloud.io/api/project_badges/measure?project=edu.schwabe.raytracer&metric=alert_status)](https://sonarcloud.io/dashboard?id=edu.schwabe.raytracer)
[![Coverage](https://sonarcloud.io/api/project_badges/measure?project=edu.schwabe.raytracer&metric=coverage)](https://sonarcloud.io/dashboard?id=edu.schwabe.raytracer)
[![Lines of Code](https://sonarcloud.io/api/project_badges/measure?project=edu.schwabe.raytracer&metric=ncloc)](https://sonarcloud.io/dashboard?id=edu.schwabe.raytracer)

# edu.schwabe.raytracer

A spectral ray tracer in C++23, vectorized by hand with SSE 4.2, AVX2 and FMA intrinsics. It renders with hero
wavelengths, GGX microfacet materials, light through glass, thin films, wax and fog, soft shadows of area lights,
diffuse interreflection and a denoiser, and shows the image in an interactive Windows UI (Win32 + OpenGL + Dear ImGui).
Private hobby and learning project, licensed under Creative Commons CC-BY-NC-SA.

![Space Station](./docs/screenshots/space-station.png)

**Space Station** (`space-station`): a corridor above the Earth's night side, with nobody in it. The low sun falls hard
through the window, whose glass has a film against reflections; outside, the station's wing, the cities' lights and the
planet's air, a shell of blue fog. Most of the lamps are off, a red beacon in a mirrored hull and an alarm lamp light
the haze at the far end, a screen lights the wall with its image, and beside an open panel a wrench and drops of water
drift. Behind its hatches lie a control room, whose wall display shows from here, a laboratory and a storage room.
Rendered at 1024 x 1024 with 6 x 6 samples per pixel, more where the pixels are noisy.

![Halloween](./docs/screenshots/halloween.png)

**Halloween** (`halloween`): the Cornell box at night. A china bunny sits on a thin pedestal, bound in polished chains
with a padlock and a ball, its shadow on a tombstone. Its light comes from narrow spots, a neon sign, candles, a
lantern, a jack-o'-lantern lit from inside and a glowing brew; a projector paints the moon and the shadow of a bat on
the wall. The beams show in a thin haze, mist lies over the floor and steam rises from the cauldron. Rendered at 1024 x
1024 with 5 x 5 samples per pixel, more where the pixels are noisy.

| ![Studio](./docs/screenshots/studio.png) | ![Cornell box](./docs/screenshots/cornell-box.png) | ![Interior](./docs/screenshots/interior.png) |
|---|---|---|
| **Studio** (`studio`): an amber glass dragon, a gold bunny, a chrome sphere on a marble pedestal and a diamond on black lacquer, lit by two softboxes | **Cornell box**: lit only by the box light in the ceiling, the glowing front wall the camera looks through (Goral et al. 1984) and the light the walls throw back; mirror and rough mirror spheres, a glass teapot | **Interior** (`interior`): a dark living room in the woods, lit by a hazy sky through its glass front, an open fire, a floor lamp and downlights; weathered boards, black marble and leather sofas, armchairs and plants as textured models, and a forest of 260 firs |

## Gallery

A selection of the predefined scenes, rendered at 512 x 512 with `--full-render` (3 x 3 samples per pixel, more where
the pixels are noisy).

| ![Forms](./docs/screenshots/forms.png) | ![Meshes](./docs/screenshots/meshes.png) |
|---|---|
| **Forms** (`forms`): every form type (spheres, boxes, cylinders, cones, capsules, rings, their rounded variants, prisms, a wedge, an octahedron, quartic surfaces, a vase turned on a lathe, meshes, planes) and CSG (a glass lens, a death star, a box with a hole, a cut sphere, a box without 27 overlapping spheres, a bunny with a tunnel), each next to a twin whose color is its surface normal | **Meshes** (`meshes`): 33 meshes of `data/meshes` in clay, under two directional lights |
| ![Procedural](./docs/screenshots/procedural.png) | ![Materials & Noise](./docs/screenshots/materials.png) |
| **Procedural** (`procedural`): a city at night that a seed generates: streets, blocks and parks, houses, flats and towers by a few rules, windows lit by chance, cars and signs in a haze; with 10000 objects and 628 point lights also the stress test | **Materials & Noise** (`materials`): metal roughness from mirror to matte, every refraction index, plastics, gold, copper, tinted glass; Perlin and Simplex noise by octaves; subsurface scattering in marble, jade, wax, skin and milk; measured silver, aluminium, gold, copper and iron |
| ![Textures](./docs/screenshots/textures.png) | ![Dispersion](./docs/screenshots/dispersion.png) |
| **Textures** (`textures`): what an image does to a surface, six pairs of the same object: the Earth's map decoded from sRGB and taken as linear, a map as roughness, a transformed checker, a tinted marble, a normal map, a leaf cut out by its opacity; under ESO's all-sky photo of Paranal | **Dispersion** (`dispersion`): white light taken apart: a slit through prisms of flint and crown glass, the spectra of a filament, a white LED, mercury and neon in a spectroscope, thin films on a soap bubble and on a puddle, and a diamond, a ball and a column of glass before small lights |
| ![Light Colors](./docs/screenshots/light-colors.png) | ![Form Lights](./docs/screenshots/form-lights.png) |
| **Light Colors** (`light-colors`): a red, a green and a blue spot add up to yellow, magenta, cyan and white, and a white figure takes one of them away in each of its shadows; below, white balls under 1900 K, illuminant A, 4000 K, D65 and 10000 K | **Form Lights** (`form-lights`): a light of every form in 24 niches: bulbs, rings, panels, a lampshade, a mesh, a vase and CSG forms, each with what its form lights in its own way: a chess figure through the ring, a rod through the hole, a teapot under the shade |
| ![Neon](./docs/screenshots/neon.png) | ![Spot Projections](./docs/screenshots/spot-projections.png) |
| **Neon** (`neon`): a sign of glowing capsules, a capped ring and a link over a wet floor; a ring lamp shows in the highlights of chrome, brushed metal, lacquer and gold | **Spot Projections** (`spot-projections`): images from spots with gobos: a stained-glass rose, the moon and a kaleidoscope on the wall, a window's light across a chair, leaves out of focus, a slide on a ball, and the rose on the floor, sharp all over through a tilted lens |
| ![Outdoors](./docs/screenshots/outdoors.png) | ![Fog Shapes](./docs/screenshots/fog-shapes.png) |
| **Outdoors** (`outdoors`): a terrace above the sea late on a September afternoon, lit by a physical sky and its sun alone; the time, the day and the place set the sun, and the sundial tells the hour | **Fog Shapes** (`fog-shapes`): fogs in the shape of solids, each with a light of its own: a box without a ball, a ghost with an ember inside, a ring around a beam, a cube with holes around a lamp, a glass ball full of smoke |

## Other sensors

The same scenes as devices see them that take the eye's place, and three scenes made for them (the bottom row).
Rendered as the gallery is, the thermal images denoised.

| ![Halloween, night vision](./docs/screenshots/halloween-night-vision.png) | ![Halloween, heat](./docs/screenshots/halloween-thermal.png) | ![Outdoors, heat](./docs/screenshots/outdoors-thermal.png) |
|---|---|---|
| **Halloween, night vision** (`halloween`, `--sensor=intensifier-3`): candles, the neon sign and the spots' beams in one colour; the ghost, half transparent and without its teal, nearly vanishes before the coffin | **Halloween, heat** (`--sensor=thermal`, 19 to 30 °C): the flames, and what they warm: the cauldron, the pedestal, the wall beside the lantern; the neon sign gives light but hardly any heat | **Outdoors, heat** (`outdoors`, `--sensor=thermal`): what the afternoon sun has warmed, and the cool shadows of the balustrade and the plants; polished gold mirrors the cold sky |
| ![City, night vision](./docs/screenshots/procedural-night-vision.png) | ![City, heat](./docs/screenshots/procedural-thermal.png) | ![Space Station, heat](./docs/screenshots/space-station-thermal.png) |
| **Procedural, night vision** (`procedural`, `--sensor=intensifier-3`): the lit windows and the street lamps' glow in the haze | **Procedural, heat** (`--sensor=thermal`): the same view without its lit windows; the street lamps warm the walls and the streets below them | **Space Station, heat** (`space-station`, `--sensor=thermal`): the patch of sunlight on the panels, the window's warm frame, and no Earth behind it: glass is opaque to heat |
| ![Night Yard](./docs/screenshots/night-yard.png) | ![Infrared Garden](./docs/screenshots/infrared-garden.png) | ![Thermal Kitchen](./docs/screenshots/thermal-kitchen.png) |
| **Night Yard** (`night-yard`): through an image intensifier's round window, lit by an infrared lamp that the eye doesn't see; someone in black fleece crouches by the fence | **Infrared Garden** (`infrared-garden`): in colour infrared living leaves and grass are red, a plastic fern isn't | **Thermal Kitchen** (`thermal-kitchen`): the pipes of the floor heating, a hand's print on the wall, hot tea and ice water; polished steel mirrors the cook's warm back |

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
  and Szirmay-Kalos 2001); Beer-Lambert absorption in transparent media
* **Dispersion and thin films**: glass refracts each wavelength by its own index (named glasses by their Sellmeier
  equations, others by an Abbe number); soap bubbles and oil on water by the interference of the light that a film's two
  sides reflect
* **Scattering**: light through marble, jade, wax, skin and milk by a reflectance profile (Christensen and Burley 2015)
  or by a random walk through the object, milk glass, and thin leaves and paper that let light through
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
  eclipses by their orbits, stars as many and as bright as the Earth's sky has; with air or without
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
* **F5** — Scene explorer: the scene's camera, background, ambient light, fog, lights and objects, all edited live.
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

The Interior scene's furniture, plants and firs are models of [Poly Haven](https://polyhaven.com/models) (CC0):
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
has it (CC0). The sun, the sky and the moonlight beyond the visible follow the reference spectra of ASTM G173-03, the
Moon's reflectance Kieffer and Stone (2005), the dark sky Patat (2003). `built_in_sensor.cpp` names the data sheets of
the sensors' responses.

The physical sky is Lukas Hosek and Alexander Wilkie's
[sky model](https://cgg.mff.cuni.cz/projects/SkylightModelling/) with its coefficients (BSD license).

The analytic forms' ray intersection tests and signed distance functions follow Inigo Quilez' articles on
[iquilezles.org](https://iquilezles.org/) ([intersectors](https://iquilezles.org/articles/intersectors/),
[distance functions](https://iquilezles.org/articles/distfunctions/)).
