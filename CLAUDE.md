# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

## Project Overview

SSE/AVX-vectorized raytracer written in C++23. Windows-only UI (Win32 API + OpenGL + ImGui). Educational/hobby project.
Uses OpenMP for parallelization. Exceptions are globally disabled (`-fno-exceptions` / stripped `/EH`); targets that
need them (e.g. mesh loading) opt in via `target_compile_options`.

Compiler flags: `/std:c++23 /arch:AVX2 /fp:precise` (MSVC; the root `CMakeLists.txt` overrides CMake's `-std:c++latest`
mapping for MSVC ≥ 19.52), `/arch:AVX2` (clang-cl), `-march=native` (GCC/Clang).
The vectorization library auto-bumps its intrinsics level when the compiler defines `__AVX__`/`__AVX2__`.
Floating point is strict with every compiler (clang and GCC with `-ffp-contract=off`): written order, IEEE special
values, FMAs only where the code asks for them (`multiplyAdd`, ...). MSVC and clang-cl render byte-identical images.
Don't add fast-math flags: they made no render faster, broke `sin`/`cos` and table indices under clang, let test
assertions pass for NaN under MSVC (`.backlog/DONE/fp-fast-ieee-compliance.md`), and MSVC's SSA optimizer miscompiles
`/fp:fast` with `/GL` (`.backlog/DONE/msvc-14-52-toolchain-modernization.md`).

## Build Commands

All configurations live in `CMakePresets.json` (CMake ≥ 4.0, Ninja generator, vcpkg manifest mode for GLEW, ImGui,
Boost.JSON, jsoncons, the scene schema's validator in the tests, and tinyexr, OpenEXR files without exceptions). The
`VCPKG_DIR` environment variable must point to the directory containing `vcpkg.exe`, which should also be on `PATH`.
Visual Studio and CLion both read the presets.
`vcpkg.json` requires Boost.JSON 1.92 or later (Boost 1.84 doesn't build with MSVC 19.52) and builds ImGui with Dear
ImGui Test Engine (the `test-engine` feature, under its own license: free for individuals, education and open source),
whose hooks are then in the app's ImGui too, idle without an engine.

| Preset           | Compiler | Build directory        |
|------------------|----------|------------------------|
| `debug`          | MSVC     | `build-debug`          |
| `release`        | MSVC     | `build-release`        |
| `clang-release`  | clang-cl | `build-clang-release`  |
| `high-precision` | MSVC     | `build-high-precision` |

`high-precision` is `release` with `VECTORIZATION_HIGH_PRECISION`: the API types in double precision. It builds and
passes the tests like the others; after changes to code written with the API types, build it too.

All presets use the `x64-windows-static` triplet. The root `CMakeLists.txt` chooses the CRT to match the triplet
(`/MT` / `/MTd` for `*-static`, `/MD` / `/MDd` otherwise). Use Ninja, not the Visual Studio `.vcxproj` generator, and
the `build-*` directories, not `cmake-build-*`.

Run these from a VS developer shell (`vcvars64.bat`), which puts `cl`, `clang-cl`, CMake and Ninja on `PATH`. With a
CMake that isn't on that `PATH` (for example CLion's bundled one), add
`-DCMAKE_MAKE_PROGRAM=C:/Users/falko/AppData/Local/Programs/CLion/bin/ninja/win/x64/ninja.exe` to the configure step.

**Configure and build:**

```bash
cmake --preset release
cmake --build --preset release                        # all targets, test DLLs included
cmake --build --preset release --target raytracerui   # or: benchmarks, sources (both), <library>.native-test
```

**Test:**

```bash
vstest.console.exe build-release/tests/vectorization.native-test/vectorization.native-test.dll
vstest.console.exe build-release/tests/primitives.native-test/primitives.native-test.dll
vstest.console.exe build-release/tests/shading.native-test/shading.native-test.dll
vstest.console.exe build-release/tests/raytracing.native-test/raytracing.native-test.dll
vstest.console.exe build-release/tests/scenemodel.native-test/scenemodel.native-test.dll
vstest.console.exe build-release/tests/raytracerui.native-test/raytracerui.native-test.dll
```

**Intrinsics levels:** the presets build the AVX2 level. Code that uses AVX2 instructions must guard them and come with
AVX and SSE 4.2 versions (SSE 4.2 is the 128-bit fallback, see `sources/vectorization/CLAUDE.md`); building the other
levels isn't required.

## Architecture

Nine targets with dependency chain:

```
raytracerui (executable: main.cpp)
└── raytracerui-core (static lib, Win32+OpenGL+ImGui: everything else, linked by its tests)
    ├── scenemodel (static lib, Boost.JSON)
    │       └── raytracing
    └── raytracing (static lib, Boost.JSON for glTF files)
            ├── primitives (static lib)
            │       └── vectorization (static lib)
            │               └── logging (static lib)
            ├── shading (static lib)
            │       └── vectorization
            └── vectorization
benchmarks (executable) ─── raytracing, logging
```

### vectorization (`sources/vectorization/`)

SIMD wrapper library over SSE4.2/AVX2/FMA intrinsics. See `sources/vectorization/CLAUDE.md` for full details.

Mid-tier vector types: `v_f32_2` (two components, `Float2`), `v_f32_3` and `v_f64_3` (three components, `Float3`),
`v_f32_4`, `v_f32_8`, `v_f64_2`, `v_f64_4`, `v_f64_8`, `v_i8_16`, `v_i8_32`, `v_i16_8`, `v_i16_16`, `v_i32_2`,
`v_i32_3`, `v_i32_4`, `v_i32_8`, `v_i64_2`, `v_i64_3`, `v_i64_4` and their unsigned counterparts `v_ui8_16` to
`v_ui64_4` (`v_i32_2`, `v_i32_3` and `v_i64_3` the masks of `v_f32_2`, `v_f32_3` and `v_f64_3`), `v_i64_8` (`v_f64_8`'s
masks) and `v_ui64_8`, the matrices `m_f32_4x4`, `m_i32_4x4`, `m_ui32_4x4`, `m_f64_4x4`, `m_i64_4x4`, `m_ui64_4x4`, and
the structures of arrays `v_f32_3x4`, `v_f32_3x8`, `v_f32_4x4`, `v_f32_4x8`, `v_f64_3x4`, `v_f64_3x8`, `v_f64_4x4`,
`v_f64_4x8` (`Float3x4`, `Float3x8`, `Float4x4`, `Float4x8`).

API tier aliases (`Float4`, `MFloat4x4`, etc.) default to single precision; define
`VECTORIZATION_HIGH_PRECISION` (the `high-precision` preset) to switch to double: every alias then names a 64-bit type
with the same API.

### primitives (`sources/primitives/`)

Ray-casting primitives with SIMD intersection tests. Types: Ray, RayCast (ray + culling + self-occlusion),
AxisAlignedBoundingBox, BoundingSphere, Facet (Havel triangle test), FacetEdges (Moeller-Trumbore), SplittingPlane,
and the facet block test (FacetLanes, FacetNormalsBlock, FacetBlockRay, FacetBlockTest: Havel for 8 facets at once),
and the analytic forms' parameters with their closed-form tests (`<Form>Geometry`: CappedConeGeometry, TorusGeometry,
LatheGeometry, ...; raytracing's forms hold one each).

### shading (`sources/shading/`)

The wavelength-independent BSDF math: the lobes behind one interface (`Lobe`: evaluate, sample, density; Lambert's,
GGX reflection and refraction, Henyey and Greenstein's phase function), the GGX lobe's terms and VNDF samplers, the
exact Fresnel reflectance, the specular albedo tables, the subsurface reflectance profile, the random walk, its
medium and its guide (Dwivedi), tangent frames, the power heuristic, seed hashes and sample sequences. raytracing keeps everything spectral and
all traversal. See
`sources/shading/CLAUDE.md`.

### raytracing (`sources/raytracing/`)

Core engine. Rendering pipeline: hero-wavelength spectral sampling (Wilkie 2014), GGX microfacet highlights and glossy
reflections by VNDF importance sampling (Heitz 2018), rough refraction (Walter et al. 2007), one spectral Fresnel
reflectance for highlights and reflections (measured metals by their complex refraction indices, F82-tint), multiple
scattering compensation (Turquin 2019), a diffuse base coupled to the specular lobe above it, Beer-Lambert absorption,
glass within glass (a ray knows the objects it is in: an ice cube in a drink, a bubble in water),
dispersion (a dielectric's index per wavelength: named glasses by their Sellmeier equations, others by an Abbe number;
a refraction whose wavelengths spread apart by more than a pixel splits into groups of them), thin films on
dielectrics (oil on water, soap bubbles: the interference of the light that a film's two sides reflect, per wavelength),
point, sphere and box lights (soft shadows; box lights by their exact form factor; their highlights on rough surfaces by
multiple importance sampling of shadow and glossy rays), images on box, disc, tube and form lights (a screen, a slide:
each shadow ray carries the image's colour at its point; an image that is dark but for small bright parts takes half
of the rays by its brightness), a honeycomb on box, disc and tube lights (a softbox's grid) and a glow that falls off
towards the edge on box, disc, tube and form lights (a mesh as a light shows its relief), spot
lights (an emitter behind a shutter in a black hull, the
beam's soft edge from their sizes, a honeycomb, a lens, barn doors, a tilted shutter, a colour gel, a (coloured) gobo, a
mirrored hull; their opening glowing by the direction, their housing optional), disc and tube lights (by their outlines'
exact form factor, soft shadows), form lights (any form but the plane glowing: convex ones by their outlines, rings by
points of their tubes, flat-sided ones by their facets, Goursat's surface and lathes by facets that stand for them, CSG
forms by their operands' facets cut to their surface, fine meshes and CSG forms of many facets by a light tree over
their facets, open meshes from both sides, a tube along a path as one light), photometric lights (the intensity by the direction from an IES
profile of type A, B or C: a point's, or with a size that of every point of the file's luminous opening or of a
rectangle or an ellipse of the scene's, with a height a box, a cylinder or an ellipsoid whose sides glow too: soft
shadows, the opening glowing by the direction, with a glow where the profile sends none),
lamps of any light type (the CIE's fluorescent, high pressure and LED illuminants, the
lines of sodium, mercury and neon, narrow bands and laser lines: spectra kept as their integral, each wavelength the
mean over its tent, so that lines between the sampled wavelengths keep their light; the glowing objects in the lamp's
spectrum; emissive materials, the ambient light and the background in a lamp's spectrum too), a colour gel on any light,
measured spectra as colours (a table by wavelength: a surface's reflectance, a gel's transmittance, a light's D65
through it; a light's measured emission as it is), an environment background as a light (an even colour, an image or a
physical sky, Hosek and Wilkie 2012, spectral, with its sun as a directional light whose disc shows, placed by the
latitude, the date, the time, the planet's axial tilt and its orbit; twilight with a blue zenith and the Earth's shadow,
the air's own glow at night, and the air between the camera and far surfaces, which fade into it; shadow rays to its
directions by its brightness, weighed
against the diffuse and glossy rays by multiple importance sampling; portals, rectangles in a room's windows that half
of those shadow rays go through, by the brightness seen through each), stars that a seed generates (as many of each
magnitude and colour as the Earth's sky has, the faint ones as their galaxy's band, turned by the place and the time),
moons and planets (balls of rock or gas with a surface from noise, their phase, rings, eclipses of the sun and of moons,
red in the planet's shadow) and several suns, placed by their orbits (ellipses), behind the sky's air or without air as
space, which takes no shadow rays but to its suns and
moons, clouds that a seed generates in the sky's air (thin layers of cirrus and altocumulus, thick ones of
stratocumulus, cumulus and thunderstorms with anvils that the camera's rays march through, from below, above or inside,
lit by the suns, the sky and the ground, carried on by the wind; the rain, snow and ice that fall from them; their
shadows on the scene and in its fog),
shadows through transmissive objects, caustics
(the light of the lamps that glass and mirrors throw on diffuse surfaces: a lens's focus, a prism's rainbow; by
photons), water whose surface the wind raises in waves with sharp crests and foam, and the net of light that they throw
on what lies in it, one bounce of diffuse interreflection (cosine-weighted rays in place of the ambient light, or
interpolated from an irradiance cache), subsurface scattering by a reflectance profile (Christensen and Burley 2015,
entry points by probe rays, King et al. 2013) or by a random walk through the object (light through thin parts; touching
objects of one medium share their light), thin translucency (a diffuse transmission lobe: leaves, paper, lampshades),
milk glass, a camera's lens (depth of field by primary rays through an opening of any number of blades, up to 32 per
pixel where it blurs, in previews and full renders; the light that the opening's edge bends as a filter
over the finished image, the rays around bright lights), many-light sampling at the hits of diffuse rays, adaptive sampling of noisy pixels, textures, environments,
cutouts and normal maps filtered over each ray's footprint (mip levels, ray cones, up to 16 lookups along a long
footprint), an edge-avoiding a-trous denoiser guided by
normals, depths and albedos, fog (volumes of air that scatter the lights' light once: beams, halos and shadow shafts
of every light type and of glowing objects, its light on surfaces too, even or with a height falloff, soft edges and
wisps, everywhere, in a box, an ellipsoid or any solid form, CSG forms and closed meshes among them).
View transform: spectrum -> XYZ -> sRGB-linear -> AgX (display-encoded, no extra sRGB encoding).
Sensors in the observer's place (`Sensor`: silicon, infrared and ultraviolet cameras, colour infrared, image
intensifiers, a thermal camera), 300 to 1100 nm or 8 to 14 micrometres, shown in false colours: surfaces with a colour
beyond the visible, infrared and ultraviolet lights, and for the thermal camera temperatures and emissivities in place
of light, the temperatures given or what light, the lamps' power, wind and sky make of them over the day (moons and
planets by their own), with what
things are made of keeping and spreading the heat; the devices' own look as an option (an intensifier's photon noise,
halos and round image, a thermal camera's pixels and noise)
(`sources/raytracing/CLAUDE.md`, Rendering pipeline, 14).
- **Scene**: Scene, SceneObject, Camera, Resources (OFF, OBJ and glTF mesh loading, HDR/PPM/PNG/JPEG textures)
- **Forms**: Sphere, Box, Plane, Disc, CappedCone (cylinder, cone), RoundCone (capsule), RoundBox, RoundedCylinder,
  Torus, CappedTorus, Link, TruncatedPyramid, HexagonalPrism, TriangularPrism, Wedge, Octahedron, QuarticSphere, Goursat
  (quartic surfaces), Lathe (a polyline profile turned around the axis: vases, glasses), WavyForm (another form's level
  top as water with waves), Mesh (triangle mesh with
  KD-tree acceleration; an OBJ file's with its texture coordinates, normals and a material per facet, its materials' opacity images as
  cutouts (leaves as cards) and their normal maps; a glTF file's alike; a loft between
  two outlines), CSGNode (union, intersection or difference of two placed solids,
  closed meshes among them, by the spans of the ray inside them; an operand may have a material of its own), CSGLayer
  (many positive solids minus many cutouts, front to back through a KD-tree over them, up to the first hit), landscapes
  (meshes that a seed generates: noise, worn down by rivers, with level clearings, the pits of uprooted trees, and
  cellars, tunnels and pits cut out of them), trees,
  bushes, ferns and grass (meshes that a seed grows by levels of branches, after Weber and Penn 1995; dead, dried,
  rotted, broken and uprooted ones, with bracket fungi)
  and the places of plants on a landscape
- **KD-Tree**: Balancers (ObjectSAH, the meshes' and the scene's default: splits the geometry, not space;
  BruteForceSAH, FixedIterationsSAH, Median, ArithmeticMean, MaxAxis, RotatingAxis) and traversers (Naive with an
  explicit stack, Wide over the tree's eight-wide view for meshes and the scene, Voxelization debug view) over a
  flat-array tree
  (`KDTreeRoot`); the scene's follows moved objects (`DynamicKDTree`), a mesh's deformations (`Mesh::deform`)
- **Shading**: SceneShader (per-light Lambert diffuse + GGX specular, inverse-square falloff, shadows with a cache,
  through transmissive objects and soft for sphere, box and directional lights), ObjectShader (12 material channels:
  diffusion, reflectance, specular, roughness, transmittance, refractionEta, emittance, subsurface, translucency, a
  film's thickness, metalness, the normal),
  concrete shaders (Const,
  HDRImage, Environment with five projections, Sky, CloudedSky, Space, IntersectionNormal, MultiplyByConst,
  Concatenating, NoiseGeneratorMap, SolidNoise: up to 8 octaves in the object's space, in one vector, TubeNoise: the
  same along a tree's branches, BoxFaces, Layered:
  channels over each other by height, slope and patches of noise, Bump: a normal channel by the slope of any other
  shader as a height, WaterWaves: such heights by the wind over the water, those finer than a pixel as roughness, Foam:
  the whitecaps over another shader's channel)
- **Color**: sRGB/Rec.2020 primaries, Bradford chromatic adaptation, AgX and ACES filmic view transforms
- **Utilities**: RGBS color type, Bitmap, HDRImage, Perlin/Simplex noise, gradient noise 8 points at a time,
  StatisticsCookie, PixelRays, ImageTiles, PassLoad, RenderProgress

### scenemodel (`sources/scenemodel/`)

The UX-centric scene model, separate from the raytracer's technical model: named lights and objects, the camera
(position, look-at point, field of view, a lens by its f-number, focus, sensor and blades), colours as picked in a colour space (sRGB, linear sRGB, XYZ, xyY, HSV,
blackbody, D65, A, a lamp, a narrow band, a measured or parametric spectrum or emission), Euler angles, brightness in
units a user tunes. Scene files are JSON (`data/scenes/*.json`, `data/scenes/scene.schema.json`, read and written with
Boost.JSON); `SceneCompiler` turns the model into the raytracer's `Scene` and keeps it in step with edits. UX data never
goes into `LightInfo`, `SceneObject` or the shaders. See `sources/scenemodel/CLAUDE.md`.

### raytracerui (`sources/raytracerui/`)

Win32+OpenGL+ImGui application. Predefined scenes (dropdown, or `--scene=<id>`; `--scene=<file>.json` opens a scene
file), in groups of related ones: the reference scenes Cornell Box (default) and Studio (a glass dragon, metals, two
softboxes); the showcases Space Station (a corridor above the Earth's night side, the low sun
through its window, a generated galaxy in its skylights, red
beacons in a haze, a control room, a laboratory and a storage room behind its hatches), Interior (a dark living room
with a glass front to a forest that a seed generates, with trees that a storm felled, lit by the sky through the glass,
a fire and lamps) and Halloween (with fog); geometry: Forms, Meshes, Procedural (a city at night that a seed generates,
10000 objects and 628 point lights in a haze); materials: Materials & Noise, Textures, Scattering, Dispersion (a dim
room: prisms in spots' beams that throw their spectra on screens, the floor and the walls, cut stones), Thin Films
(a cloud of soap bubbles over ponds with oil on them, under a sky); light color: Light Colors, Color Rendering
(lamps over measured colour patches: metamerism); light sources: Light Shapes, Light Textures (images and honeycombs on
lights), Form Lights, Mesh Lights (fine meshes and a tube along a path as lights), Neon; spots: Spots, Spot Optics, Spot
Projections, Spot Reflectors; photometric lights: Photometric, Luminaires (with a size); sky and air: Outdoors (a
terrace with a sundial under a physical sky with its sun), Alien Sky (dusk with two suns, two moons, a ringed planet and
the first stars, placed by their orbits, and clouds lit from below), Fog Shapes (fogs in the shape of CSG forms and a
mesh); camera: Lens (depth of field and the rays around
lamps), Portrait (a dragon's head before a bright room that a portrait lens blurs); sensors: Night Yard (an image intensifier, an infrared illuminator), Infrared Garden (colour infrared), Thermal
Kitchen (heat). All but Procedural and Meshes (built in code) are scene files in `data/scenes`; none has an ambient
light. Measurements name scenes as they were called then: Lighting is Light Colors now, Shading is Textures, Showcase is
Studio, Lamps is Color Rendering, Clear Sky is part of Outdoors, and Procedural was a grid of 8000 spheres and boxes
with 343 point lights. Opening a scene moves the view to its camera, R resets it there. `--exit-after-render` renders
without showing a window and exits once the image is saved as `ray-traced.png`; `--save-hdr=<file>` saves that image
also scene-referred (PFM, Radiance HDR or OpenEXR, by the extension), `--save-spectral=<file>.exr` its spectra (8 bins
of 50 nm, the spectral OpenEXR layout of Fichet et al. 2021); `--sensor=<name>` (the camera's sensor, also in the
explorer), `--full-render`, `--exposure=<stops>` and `--max-trace-depth=<n>` are listed in
`sources/raytracerui/CLAUDE.md`. With `--exit-after-render`, an option whose value doesn't read ends the app before it
renders (exit code 2), and a file that isn't saved gives the exit code 1. Runtime-configurable: KD-tree balancer, trace
depth, super-sampling, tile size, FOV, interaction mode (Camera/Object/Light), display mode
(image/timing/depth/spectral: each render keeps all four, a switch repaints without rendering, Save As saves the shown
one). ImGui panels toggled via F1-F5; F5 is the scene explorer (camera, background, ambient light, fog, lights and
objects with their materials edited live, lights and objects added, duplicated and deleted, scene files opened, reloaded
and saved; its selection is what Light and Object mode drag, a fog in Object mode). Object and Light mode outline every
object's or light's box over the image, the hovered one and the selection highlighted; a left click selects the object
or light under the cursor, by the render's pass index map (point lights and directional lights' anchors by a box of 20
pixels around them; Light mode the background's portals too, by their rectangles, Object mode the fogs, by a box at
their middle or their bounds). Camera mode leaves objects and lights alone. The Metrics panel shows the selection's
faces, bounds and KD-tree. Renders that take longer than half a second (by the average of the last ones) show their
tiles while they run, over the dimmed previous image (Progressive display in `sources/raytracerui/CLAUDE.md`).

### logging (`sources/logging/`)

Thread-safe logging with dedicated worker thread. LogScope produces lazy-evaluated LogEntries; Logger singleton
routes to stdout/stderr/file/DisplayBuffer. DisplayBuffer is a 10k-line circular buffer for UI display; its revision
counts its changes, so the Log panel takes a new snapshot only when there is one.

### benchmarks (`sources/benchmarks/`)

RDTSC-based intersection micro-benchmarks (`timeStamp()`: the counter between two `lfence`, so that no instruction of
the measured code runs before or after its stamp). Pins to single core, measures cycles/intersection for AABB, Sphere,
Plane, and Mesh facet intersections across 4 ray directions, and for the curved forms over 256 rays through their
bounds in all directions (what the forms' `getIndividualIntersectionCosts()` come from).

Mesh benchmarks (`mesh_benchmarks.cpp`) time KD-tree traversal plus the leaf loop on `meshes/teapot.off` and
`meshes/dragon2.off` (coherent and incoherent ray sets, nearest and any hit, the spans of a closed mesh) and log leaf
statistics, per-ray counters and hit checksums (and how many rays' first span bound isn't their nearest hit). Options:
`--data=<dir>` (working directory for the mesh files), `--only=intersections|meshes|scenes|deformations|csg|memory`,
`--repetitions=<n>`, `--core=<n>`, `--mesh=<file>` (repeatable). Compare variants by the median "best" core cycles/ray
over 5 alternating runs each; see `.backlog/DONE/mesh-traversal-benchmark.md` for the baseline and its noise.

Scene benchmarks (`scene_benchmarks.cpp`, `--only=scenes`) move 1 object, 1 %, 10 %, 25 % or all of 8000 objects 100 times and
compare the scene graph's updates with full builds, and the rays in the updated graph with those in a new one (a
warning where they hit something else). They run before the process gets its high priority class, in which the threads
that build a tree together take about ten times as long.

Deformation benchmarks (`deformation_benchmarks.cpp`, `--only=deformations`, also before that) wave, twist, bend and
crumple the meshes over 64 frames and back, and compare the frames with new trees, and the rays in the deformed mesh
with those in a mesh with a new tree (a warning where they hit something else).

CSG benchmarks (`csg_benchmarks.cpp`, `--only=csg`, also before that) build the test models of "CSG Ray Tracing
Revisited" (spheres on a plate, cut out of it, a box minus overlapping spheres; 10 to 10^5 operands) as a CSG layer, a
layer whose operands keep matrices and a balanced tree of CSG nodes (up to 2^15 operands), and log their cycles per ray
(and the estimate the scene's SAH takes), build times and bytes per operand (`allocation_counter.cpp` counts what
operator new hands out), with a warning where the layer and the nodes hit something else.

Mesh memory (`mesh_memory_benchmarks.cpp`, `--only=memory`, also before that) loads the meshes (`--mesh`, OBJ files
too) with the object SAH and with planes that split the facets (the brute force SAH) and logs their bytes per facet:
as operator new handed them out, and by what they are for (`Mesh::getMemory()`: vertices, facets, hits, planes,
leaves, nodes, tree, deformation; the node lists' aligned allocations aren't the operator's).

## Threading Model

The `Raytracer` class runs rendering on a background `std::jthread` worker thread. The UI thread triggers renders via
`Raytracer::trigger()`, which is non-blocking. Render completion is marshalled back to the UI thread via
`PostMessage(WM_RENDER_COMPLETE)`.

**Enqueue work pattern**: `Raytracer::enqueueWork(std::function<void()>)` stores a callback under the mutex. The worker
thread executes pending work *before* each trace, on the same thread. This serializes scene modifications (e.g. KD-tree
rebuilds) with rendering — no concurrent access, no UI blocking. Rapid enqueues overwrite previous pending work, so
only the last one takes effect. Use this pattern for any scene mutation that must not race with rendering. The worker
takes the pending work and the render request under one lock, so work enqueued after that comes with a later request
(trigger after enqueueing) and runs before its render. A render triggered as `cancellable` (the UI's slow ones) stops
at its next image tile when a newer request comes, and its observer isn't notified; the others finish first, unless
they have taken longer than `cancellableAfter` (the UI's: half a second).
`Raytracer::stop()` (the UI's destructor: the window closing) stops any render at its next tile or record, unnotified;
it waited for a full render's end (minutes).

## Testing

- Tests live in `tests/vectorization.native-test/` — covers all vectorization operations
- `tests/raytracerui.native-test` draws the scene explorer in an ImGui context without a window or renderer (every
  catalog scene but Meshes, each light and object selected) and drives `SceneSession`; Dear ImGui Test Engine clicks,
  drags and types into the panel (`PanelDriver`; its checks are `IM_CHECK`s on the engine's coroutine). It picks in a
  rendered pass index map (`ScenePicker`, `ScreenProjection`, the overlay's boxes) and sends mouse messages to a hidden
  `WindowsRaytracerUI` (hover, click, drag). The executor resets the working directory before each test, so each test
  starts with `enterDataDirectory()` (`data/`, where the scenes load from)
- **Windows/VS**: Uses MS CppUnitTest (`<CppUnitTest.h>`). Tests build as a shared library (.dll) for VS Test Explorer.
  Uses `TEST_CLASS(NameTest)` / `TEST_METHOD(camelCaseAction)` macros, assertions via `Assert::AreEqual()` etc.
- Test file naming mirrors source: `component_128d.cpp` -> `component_128d_test.cpp`
- Buffers handed to SIMD loads/stores or pointer constructors (`v_f32_4{arr.data()}`) must be declared
  `alignas(XMM_ALIGNMENT)` / `alignas(YMM_ALIGNMENT)`. MSVC usually tolerates misalignment, but clang crashes on it.
- Tests of -0, infinity or NaN arithmetic pass their operands through `opaque()`
  (`tests/vectorization.native-test/include/opaque.h`), so that they run the instructions, not the compiler's constant
  folding
- `tests/*/src/test_module.cpp` holds each DLL's `TEST_MODULE_INITIALIZE`: Debug asserts go to stderr instead of a
  modal dialog, and the raytracing tests pin the OpenMP runtime, which the test executor would otherwise unload
  under live worker threads

### Regression Tests

Normal logs right after start (the `Pass` lines only with `--pass-load`):

```
[0.000] - INFO Epsilon : Machine epsilon for float is 1.19209e-07
[0.000] - INFO Epsilon : Machine epsilon for double is 2.22045e-16
[0.000] - INFO Main : Working directory: D:\edu.schwabe.raytracer\data
[0.001] - INFO Main : Scene: Cornell Box
[0.058] - INFO Mesh : Loaded 36961 bytes from file meshes/teapot.off
[0.060] - INFO KDTree : Built KD-tree for 1452 nodes in 4331288 cycles
[0.060] - INFO Mesh : loaded meshes/teapot.off: 726 vertices, 1452 faces
[0.060] - INFO Scene : Building culling tree for scene with 13 finite scene objects
[0.060] - INFO KDTree : Built KD-tree for 13 nodes in 76953 cycles
[0.060] - INFO Scene : Tree depth=8 nodes=17
[0.060] - INFO Scene : done
[0.065] - INFO UI : Resizing output to 512x512
[0.069] - INFO Raytracer : Raytrace 1 (512x512):
[0.153] - INFO Raytracer : Pass caustics: 0.0301s, 21.8 cores busy (0.656s CPU)
[0.153] - INFO Raytracer : Caustics: 31107 photons landed of 131072
[0.168] - INFO Raytracer : Pass records 32: 0.0147s, 32 threads busy 0.0098/0.0111/0.0147s (min/mean/max), imbalance 1.32, tail 0.0049s, 17.0 cores busy (0.250s CPU)
[0.214] - INFO Raytracer : Pass records 16: 0.0283s, 32 threads busy 0.0202/0.0236/0.0283s (min/mean/max), imbalance 1.20, tail 0.0081s, 16.0 cores busy (0.453s CPU)
[0.280] - INFO Raytracer : Pass records 8: 0.0653s, 32 threads busy 0.0509/0.0575/0.0652s (min/mean/max), imbalance 1.13, tail 0.0143s, 27.3 cores busy (1.781s CPU)
[0.425] - INFO Raytracer : Pass records 4: 0.1409s, 32 threads busy 0.1268/0.1321/0.1409s (min/mean/max), imbalance 1.07, tail 0.0141s, 31.7 cores busy (4.469s CPU)
[0.432] - INFO Raytracer : Irradiance cache: 6479 records
[0.630] - INFO Raytracer : Pass first round: 0.1977s, 32 threads busy 0.1946/0.1953/0.1977s (min/mean/max), imbalance 1.01, tail 0.0031s, 29.0 cores busy (5.734s CPU)
[0.671] - INFO Raytracer : Pass denoising: 0.0412s, 20.8 cores busy (0.859s CPU)
[0.671] - INFO Raytracer : Pass trace: 0.5500s, 27.4 cores busy (15.047s CPU)
[0.671] - INFO Raytracer : Duration: 0.602210s
[0.673] - INFO UI : primaryRays 262144/0
[0.673] - INFO UI : secondaryRays 6098461/627943
[0.673] - INFO UI : shadowRays 13774269/12197225
[0.673] - INFO UI : objectShadowRays 13934756/11752149
[0.673] - INFO UI : kdTree nodesVisited=89466957 rootOverlapMisses=14
[0.673] - INFO UI : Saving ray-traced image ...
[0.691] - INFO UI : ray-traced.png saved: 1
```

The ray counters and the number of irradiance records are deterministic for a build (glossy reflections, diffuse rays
and area lights sample by integer hashes of the pixel and sub-sample; the records come level by level; each image
tile and chunk of records starts with a fresh shadow cache, so the threads' scheduling doesn't show); timings vary.
The shadow cache's counters (shadowRays, objectShadowRays, nodesVisited) change with the tile size (`--tile-size`);
image and counters don't depend on the number of threads (`OMP_NUM_THREADS`).
The `Pass` lines (`PassLoad`, with `--pass-load`) show how busy the threads were in each pass: the time each thread
worked until its loop ended (min/mean/max), the imbalance (max over mean), the tail (first thread done to last) and
the cores busy by the process's CPU time over the pass's wall time; `Pass trace` is the whole render.
The photons of the caustics (`Caustics:`, none landed or no line in scenes whose lamps meet no glass or mirror) come
first. The diffuse rays (512 per irradiance record, up to 32 per hit where the records don't cover it fully, one bounce)
make up most of the secondary rays, the two box lights (the ceiling's and the front wall's, up to 32 shadow rays per hit
each, fewer at the hits of diffuse rays, and in previews 9 where those agree and the hit takes no highlight) most of the
shadow rays. The duration includes the records (until the `Irradiance cache` line) and the preview's denoising.

Baseline numbers incorporate: CMake Unity compilation, LTCG, FMA3 intrinsics, ObjectSAH default balancers
(meshes and scene), sweep-based SAH partitioning, RGBS color type, precompiled headers.

### Rendering a scene

Check each change that affects the image with exactly three renders in the default configuration (release build,
fast preview at 512x512, no further options): `cornell-box` (the regression baseline), `light-colors` and `studio`
(meshes, glass, metals, sphere and box lights). Look at each result and compare it with the same render before the
change. No other scenes, resolutions or options for these checks:

```bash
cd data
../build-release/sources/raytracerui/raytracerui.exe --scene=<id> --exit-after-render
```

A change to an algorithm or another improvement (sampling, shading, traversal, scheduling, performance) gets a quick,
rough check of four things with these renders, against the state before: the render time (the `Duration` lines), the
metrics (ray and KD-tree counters, irradiance records), the CPU load (how busy the cores are during the render: add
`--pass-load` for the log's `Pass` lines, their cores busy, imbalance and tail) and the render result. No sweep over
configurations, scenes, object types or shading variants; changes that don't touch the rendering itself (a new scene,
an output format) don't need it. A backlog item may ask for more (e.g. `.backlog/DONE/rendering-image-tiles.md`), and
the performance review below takes scenes of its own.

- The app renders the scene once at the fast-preview size (512x512 in release) without showing its window, saves
  `data/ray-traced.png`, logs the ray counters and exits. Read the PNG to judge it; compare `data/raytracer.log` with
  a baseline.
- Only when the user asks for it, not for the checks: `--full-render` renders that image like Enter does (3x3
  samples per pixel in release, up to 3 further rounds where they spread, not denoised; the fast preview is): use it
  to judge aliasing, glossy reflections and soft shadows.
  `--exposure=<stops>` brightens or darkens the image, `--max-trace-depth=<n>` traces secondary rays also in debug
  builds (`MAX_TRACE_DEPTH` is 0 there).
  `--glossy-samples=0 --area-light-rays=0 --diffuse-samples=0` turns the distribution ray tracing off (Whitted:
  mirror reflections, hard shadows, no interreflection: the scenes have no ambient light, its stand-in), which also
  makes renders much faster.
- Screenshots for the README (`docs/screenshots`), always so: a full render at level 2 of super-sampling
  (`--super-sampling=2`, 3 x 3 samples per pixel, no higher) on 6 cores only, at low priority and in the background, as
  others work on the same machine. The affinity below is 6 of the i9-14900KF's E-cores; the image doesn't depend on the
  number of threads. Thermal images are denoised (`--full-render-denoise=1`). From `data/` in Git Bash:

  ```bash
  OMP_NUM_THREADS=6 cmd //c "start /affinity FC000000 /low /b /wait ..\build-release\sources\raytracerui\raytracerui.exe --scene=<id> --exit-after-render --full-render --super-sampling=2"
  ```

  MUST: a changed scene gets new screenshots. Once a topic is done that changed a scene (its file or code, its meshes or
  textures) or how it renders (a preview before and after differs visibly), render all of the scene's screenshots in the
  README again before reporting the topic as done, look at each and check that its caption still fits. A scene without a
  screenshot needs none. The files and their options:
    - `<id>.png`: the scene as it is, 512 x 512; `space-station.png` and `halloween.png` 1024 x 1024, by a throwaway
      build with `FAST_PREVIEW_SIZE` (`main.cpp`) set to that
    - `<id>-thermal.png`: `--sensor=thermal --full-render-denoise=1` (`thermal-kitchen.png` the latter alone);
      `halloween-thermal.png` and `space-station-thermal.png` from a copy of the scene with `"temperatureRange"` in its
      camera, `[19, 30]` and `[19, 23]`: a few degrees don't fill the palette then
    - `<id>-night-vision.png`: `--sensor=intensifier-3`
    - `portrait.png`: `--full-render-denoise=1` (a blur of 46 pixels is grainy at 3 x 3 samples)

  A scene that doesn't load leaves the last `ray-traced.png` in place: check the log for errors and the image's time.
  The README shows them in one layout: the two large ones side by side in a table row of two equal columns, all others
  in HTML tables of three equal columns, each image as wide as its column with its caption below. A new one goes into that grid, not into a Markdown
  table, whose first row is centered and the others not.
- Noise, also only when asked: render the same image with `--seed=0` and `--seed=1` (other sample patterns) and
  compare them, previews with `--denoise=0` to see their noise; a full render with `--super-sampling=7
  --glossy-clamp=0 --adaptive-rounds=0 --irradiance-caching=0` serves as a reference.
  `.backlog/DONE/rendering-distribution-noise.md` has the method and the measurements.
- Scene ids are listed in `sources/raytracerui/src/tests/SceneCatalog.cpp` (`cornell-box`, `studio`, `forms`,
  `meshes`, `materials`, `light-colors`, ...); most are scene files in `data/scenes`. The test scenes cover
  forms, lights, shaders, materials and meshes; render the ones beyond the three checks only when asked, or for the
  README's screenshots (above).
- The logger writes `raytracer.log` only when the app exits, so wait for the process to end before reading it. Each
  start overwrites both files.
- To compare against a commit, build that commit's `raytracerui` in a throwaway worktree with a short build directory
  (Windows path length) and render the same scene; byte-identical PNGs mean an unchanged image.
- With `--exit-after-render`, a failed assert or debug CRT check doesn't open a dialog: the message goes to stderr
  (redirect it, e.g. `Start-Process -RedirectStandardError`), the log notes the abort and the exit code is 3.
- The `clang-release` build copies `libomp.dll` next to its executables and test DLLs (`copy_openmp_runtime` in the
  root `CMakeLists.txt`), so they start outside a developer shell.

### Performance review

Every change to the raytracing computations (code that runs per frame, light, hit, ray or sample: the raytracing,
shading and primitives libraries and the vectorization library under them) gets a performance review before it is
done, besides the three renders above:

- Profile the app with several scenes that run the changed code: the catalog scenes whose lights, objects or materials
  take it (`SceneCatalog.cpp`; e.g. Color Rendering for lamp spectra, Spot Reflectors for mirrored spot hulls, Scattering
  for subsurface scattering, Form Lights for form lights, Dispersion for dispersive glass and films, Halloween and Fog
  Shapes
  for fog), previews and full renders,
  besides the three check scenes. A
  sampling profile of a release build with debug information (`/Z7` and `/DEBUG` patched into a throwaway build
  directory's `build.ninja`): the sampler over `dbghelp` that `.backlog/DONE/rendering-performance.md` describes (no
  administrator rights; its source isn't in the repository), or `VSDiagnostics.exe` or `xperf` from an elevated shell.
- Focus on the changed parts: their functions' shares of the busy samples and the scenes' render times (`Duration`,
  and the `Pass` lines' CPU time with `--pass-load`) against a build of the state before the change. Single runs
  scatter by 5 to 10 %: differences of a few percent need paired runs
  (`.backlog/DONE/rendering-runtime-support-costs.md`: both builds at once, one thread each pinned to a P-core of its
  own, swapped every round, the ratios of their CPU times over 6 to 10 rounds).
- Fix a regression before the change is done, and measure the fix the same way. Where the cost is what the change
  buys (more rays, a new effect), measure it and name it in the backlog item.
- Write the changed code vectorized from the start (Development Rules, *Scalar code in vectorized code*), and keep to
  what the past performance items found (`.backlog/DONE/rendering-performance.md`,
  `.backlog/DONE/rendering-runtime-support-costs.md`, `.backlog/DONE/simd-*.md`):
    - The shadow rays and the scene's tree are 50 to 75 % of a render: work that adds rays or object tests costs the
      most, and cheap tests go first (an object's box or plane in world space before its form's test, any-hit queries
      that stop at the first occluder).
    - A change can slow scenes that never run it: whether the linker inlines a small hot function depends on the code
      elsewhere (2.7 % of Cornell Box). Compare the profiles of both states, and mark the calls that a profile shows
      left out of line with `ARCH_INLINE_CALLS`; no others.
    - Nothing per ray, hit or sample that reads as the tidy choice and pays for it: checked casts (`dynamic_cast`),
      heap allocations, copies of containers or large structs, hashing, linear searches; pointers and indices are set
      once (the environment's pointer, the hit's own light by its index). Each of these cost 1 to 5 % of a scene.
    - What is constant per frame, light, hit or pixel is computed there (the spectral contexts, a light's set-up, the
      sample sequence's shift), not per sample or lane.
    - 8 items at a time in `Float8` lanes, gathers by index vectors, vectors kept in registers instead of lane buffers
      in memory; a branch that skips costly work for most inputs stays a branch.

## Code Style

- Formatting: `.clang-format` (LLVM-based, 120-column limit)
- Linting: `.clang-tidy` (clang-diagnostic-*, clang-analyzer-*, modernize-* but the checks it excludes with the reason,
  and the checks on `noexcept` and dropped results)
- Compiler warnings: `/W4` (MSVC)
- Defines always set: `UNICODE`, `_UNICODE`, `WIN32_LEAN_AND_MEAN`, `NOMINMAX`

## Data

Meshes and textures are files of the repository (`data/meshes`, `data/textures`), kept byte for byte
(`data/.gitattributes`: no line ending conversion; `data/.gitignore` ignores the images and logs the app writes into
`data/`, not the two folders' files). A file above 50 MB doesn't go in: GitHub warns from there. The spot lights'
gobos (`data/gobos/*.ppm`, small generated images; `leaves` and `sunset` by `tools/make_gobos.py`), the Light Textures scene's test card
(`data/textures/test_card.ppm`, generated) and star field (`star_field.ppm`, generated), the photometric lights' profiles (`data/ies/*.ies`, generated), the
measured spectra (`data/spectra/*.csv`: the CIE's 14 test colour samples of CIE 13.3:1995, from the CIE's dataset DOI
10.25039/CIE.DS.wuiuu9cz under CC BY-SA 4.0, named in each file's header) and the measured emissions
(`data/emissions/*.csv`: the CIE's daylight illuminants D50 of ISO/CIE 11664-2:2022, DOI 10.25039/CIE.DS.etgmuqt5, and
D55 and D75 of CIE 015:2018, DOIs 10.25039/CIE.DS.qewfb3kp and 10.25039/CIE.DS.9fvcmrk4, all under CC BY-SA 4.0, named
in each file's header) are in the repository too. For the sensors, which look beyond the visible: 17 reflectances of the
USGS Spectral Library 7 to 1100 nm (`data/spectra/usgs-*.csv`, DOI 10.3133/ds1035, public domain), human skin's of
NIST's reference data (`nist-skin*.csv`, DOI 10.18434/M38597), the light that a metre of water lets through
(`water-1m.csv`, Segelstein 1981 by refractiveindex.info, CC0) and the Moon's and the
dark sky's light (`data/emissions/moonlight.csv`, `night-sky.csv`), all by `tools/make_measured_spectra.py` from files
it names; what single leaves reflect and let through, 400 to 1100 nm (`data/spectra/leaf-*-reflectance.csv`,
`-transmittance.csv` and `-body.csv`, the reflectance below the surface, for a leaf with a sheen: a fresh and a light broadleaf, a needle, a blade of grass, a dry leaf; the leaf model PROSPECT-D,
Féret et al. 2017, by `tools/make_leaf_spectra.py` with the coefficients of the R package prospect 1.7.0, MIT, whose
file it takes as its argument and which isn't in the repository; each file's header names them), which the plant
presets, the Interior's forest and the Sensors scenes' grass take; `tools/make_sensor_scenes.py` (needs Pillow) writes the Sensors scenes, their tufts of grass
(`grass_patch.obj`) and heat patterns (`floor_heating.png`, `handprint.png`). A model is an OBJ file with its MTL file
beside it in `meshes/`
and its materials' images in `textures/` (colour, roughness, metalness, normal map, opacity), or a glTF file in
`meshes/` with its images inside or beside it (`tools/make_interior_models.py` writes the Interior scene's furniture and
the Sensors scenes' plants from Poly
Haven's CC0 assets, in Blender; the README credits them; `tools/make_dispersion_models.py` the Dispersion
scene's cut stones and a film's thickness as images (`soap_film.png`, `oil_film.png`);
`tools/make_thin_films_scene.py` the Thin Films scene;
`tools/make_city_textures.py` the lit windows and the walls of the Procedural scene's city (`city_windows.png`,
`city_facade.png`);
`tools/make_station_models.py` the Space Station scene's meshes (`station_*.obj`) with the rooms' images, by
`station_kit.py` (what they share) and a file per room (`station_control_room.py`, `station_lab.py`, `station_storage.py`),
`tools/make_station_textures.py` its images (`station_*.png`) and the planet's (`planet_day.jpg`,
`planet_night.jpg`, from NASA's Blue Marble and Black Marble, which the README credits), `tools/make_station_scene.py`
its scene file; the three need numpy and Pillow;
`tools/make_texture_cards.py` the leaf cards with the potted
plant's images and the relief slab with its generated normal map). The UI executable must be run from or with access to the
`data/` directory.

## Research documents

Papers and patents for research lie in `.documents/<topic>/`, listed in `.documents/CLAUDE.md`: look there before
designing something on their topics. NEVER commit an original PDF; knowledge from them goes into Markdown files.

## Naming Conventions

- **Files and folders**: snake_case, lowercase (`replace_component_128s.h`, `blend_masked_128d.cpp`,
  `swizzled_blends/`, ...)
- Types/classes: PascalCase (`AxisAlignedBoundingBox`, `BoundingSphere`, ...)
- Constant builder functions: PascalCase (`MaskAll<T>()`, `One<T>()`, `OneW<T>()`, ...)
- Methods/functions: camelCase (`nearestIntersection()`, `replaceComponent()`, ...)
- SIMD vector types: `v_{type}_{width}` pattern (`v_f32_4`, `v_ui32_4`, ...)
- Namespaces match library names: `vectorization`, `primitives`, `raytracer`
- Commit messages: conventional commits (`fix:`, `feat:`, `refactor:`, `cleanup:`, `docs:`, `test:`)

## Precompiled Headers

Each target has a `src/stdafx.h` used as PCH via `target_precompile_headers`. The vectorization library itself has no
PCH (narrow per-file includes). Raytracing's stdafx.h contains `using namespace std;` — files that include Windows
headers (e.g. `save_png.cpp`) must be excluded via `SKIP_PRECOMPILE_HEADERS` to avoid `std::byte` ambiguity.

## Development Rules

- DO NOT revert user changes — assume they are intentional cleanups. If there is a conflict you cannot
  resolve, ask the user for feedback instead of silently reverting.
- When editing a file, change ONLY what was explicitly requested. Do not remove comments, reformat
  surrounding code, or rewrite files when a targeted edit suffices.
- Outside the vectorization library, use API-tier type aliases (`Float`, `Float4`, `Float8`) instead of
  internal types (`Float_32`, `v_f32_4`, `v_f32_8`). This applies to source files, headers, and tests.
- Within a library's own source files, use narrow/specific includes (e.g.
  `#include "vectorization/functions/copysign.h"`),
  not broad aggregator includes. Broad includes can cause cyclic dependencies, especially within the vectorization
  library.
  Consuming libraries and executables (`#include <...>`) should use the barrel header (e.g.
  `#include <vectorization.h>`).
- Tests should include only the barrel header (`#include <vectorization.h>`), not narrow
  vectorization includes.
- MUST vectorize computations by default using the types from the vectorization library; fall back to scalar
  computations only where evidence shows it is of advantage in terms of performance. NEVER use scalar computations by
  default or with the reasoning that it would result in cleaner code.
- Ternary conditional selects of the form `f(x) = cond(x) ? g(x) : h(x)` MUST use the `select` and/or `blend`
  functions from the vectorization library by default; a scalar fallback must be reasonable and founded in evidence.
- Swizzle-like conversions of the form `v2 = VectorType(v.[xyzw], ...)`, reading vectors by accessing their scalar
  components individually, MUST use the swizzle functions from the vectorization library by default; a scalar
  fallback must be reasonable and founded in evidence.
- Code with the API-tier aliases MUST NOT assume a fixed type for its literals: `VECTORIZATION_HIGH_PRECISION` makes
  `Float` a double, and `0.02f` is then less than 0.02. No `f` (or `u`) suffixes, no `Float{0.4f}`, no `float` where a
  value meets the aliases: write the constant functions wherever there is one for the value (`Zero<Float>()`,
  `One<Float>()`, `Half<Float>()`, `NegativeOne<Float>()`, `Pi<Float>()`, ...; `OneHalf<Float>()` is one and a half,
  1.5, not a half), never `static_cast<Float>(1)`: a named constant of such a value is `const`, not `constexpr`, and is
  set before `main`: don't initialize another file's static from it (it may still be 0, seen with clang-cl). The vectors
  and `RGBS` have them too (`Half<Float4>()`, `OneY<Float3>()`, `One<RGBS>()`, not `RGBS(1, 1, 1)`). Other values are
  the decimal as a double cast to the alias, `static_cast<Float>(0.02)` (also in `constexpr` contexts), whole numbers
  without a fraction, `static_cast<Float>(3)`. A variable initialized with such a cast or constant function is `auto`:
  `constexpr auto Threshold = static_cast<Float>(0.02);` (clang-tidy's `modernize-use-auto`). Tables and lists of
  constants: whole numbers as they are (`{0, 1, 2, 3}`), decimals through `floatArray({0.25, 0.4})`
  (`raytracing/common/float_array.h`), a colour space's 3 x 3 coefficients through `colorMatrix({...})`. The same goes
  for the tests, their expected values and tolerances. Fixed-precision code (`Float_32`, `v_f32_4`, ...) and the std,
  Windows, OpenGL and ImGui types keep their own literals.
- The vectorization library's `atan2(x, y)` takes x first, scalar and vector alike, `std::atan2(y, x)` takes y first:
  swap the arguments when rewriting one into the other. Qualify scalar calls (`vectorization::atan2`, `std::atan2`):
  raytracing's precompiled header has `using namespace std`, so an unqualified one may be either.
- Every function whose result is the reason to call it MUST be `[[nodiscard]]`, on its first declaration: free, static
  and `const` member functions, operators that return a new value, factories, functions that report a failure, helpers
  in anonymous namespaces. An override needs it as well. The types that are values in themselves have the attribute on
  the type (the vectorization library's vectors and matrices, `primitives`' types, `RGBS`, `Spectrum`), and functions
  that return one by value don't repeat it, except `const` member functions that return it by an alias (`Float4`,
  `Size2`, `SpectralVector`): clang-tidy's `modernize-use-nodiscard`, which checks the `const` member functions only,
  doesn't look through aliases. Not for functions called for their effect, whose result is a by-product: assignments,
  `Raytracer::trigger`, the explorer's rows, `SceneSession::open` and the like (`lastError()` keeps the failure). A
  dropped result that the compilers report is a bug, or the function shouldn't be marked: no `(void)` without a reason.
- Functions (constructors too) that only compute from their arguments and members, or read and write members, MUST be
  `noexcept`: intersections, bounds, samples, noise, colours, getters and setters. Not those that allocate (also by
  copying a string or a vector), read or write files, start threads, lock, or call a `std::function`. A virtual
  function is `noexcept` only where every override can be, the tests' included.

### Scalar code in vectorized code: patterns to look out for

When writing or reviewing code that works on the vector types, look for these patterns and vectorize them
(`.backlog/DONE/simd-scalar-hot-paths.md` and `.backlog/DONE/simd-scalar-style-cleanups.md` have the cases and their
measurements):

- **Extract and rebuild**: components read one by one (`x(v)`, `store` into an array) and a vector built from them
  again. MUST be swizzles, blends and swizzled blends: `blend<...>(v, Zero<Float4>())` or `OneW<Float4>()` to set
  lanes, `lowerHalf` / `upperHalf` and `Float8(lower, upper)` to move lanes across the halves of a `Float8`
  (`spectral::shiftWavelengths`), a constant vector of signs or weights for what differs per lane
  (`mirrorBallCoordinates`).
- **Broadcast round trip**: `x()` of a value that is the same in every lane, used in scalar arithmetic and broadcast
  again (`Float4(min(abs(x(cosine)), 1))`). MUST stay a vector along the chain: take the `v` variants (`dot3v`,
  `length3v`, `maxv`), pass `const Float4&`, and call `x()` once at the end, where a scalar is what is needed (a
  member, a counter, a branch). Say in a comment that the lanes are the same where that isn't obvious.
- **Scalar choice of a vector**: a ternary or `if` that picks one of two vectors, or a factor of 1 or -1 that a vector
  is multiplied with (`normal * (inside ? -1 : 1)`). MUST be a `select` by the mask of the comparison
  (`smoothedNdotI < Zero<Float4>()`), or by `convert<Float4::VectorBoolType>(flag)` for a `bool`; the choice per lane
  by a mask built with swizzles and blends (`Box`'s `faceCoordinates`).
- **Mask lanes tested one by one**: `x(a > b) | x(c > d)`, a chain of scalar comparisons of components, an `if` /
  `else if` over them. MUST combine the masks (`&`, `|`, `andnot`) and test once (`anyTrue`, `allTrue`); an index
  among the lanes comes from the mask's bits (`isNegative(mask)`, `std::countr_zero`: `BoxFacesShader::sample`), not
  from nested ternaries.
- **Horizontal reductions one by one**: several `horizontalSum`, `dot3` or `length3` calls whose scalars go into one
  vector. MUST reduce in lanes: the partial sums as the rows of a `Float4x4`, a `transpose`, then sums of whole vectors
  (`spectral::spectrumToXYZ`); `MFloat4x4 * v` for the dot products with three axes. Keep the order of the additions
  where an image's bytes depend on it (`horizontalSumv` documents its own).
- **Long-latency scalar operations** (`sqrt`, a division, `std::sin`, `cos`, `asin`, `acos`, `atan2`, `exp`, `log`,
  `pow`): first remove them, then put what remains into lanes. MUST look for the identity that does without the
  inverse function (`halfAngleSum`: half the sum of two angles from their sines by square roots, 4 ns instead of 13),
  the root of a square that is a `min` or `max` of the unsquared values, the function that is a step for its
  arguments (a `select`), and for the value that is constant per light, hit or pixel and computed per sample (hoist
  it; one logarithm per pixel, not per sub-sample). Independent terms of what remains go into the lanes of one vector
  (two square roots as one `sqrt` of a `Float4`).
- **Loops over independent items** (samples, lights, records, taps, corners, edges, octaves) with the same arithmetic
  per item. MUST compute 8 items at a time in `Float8` lanes (`Float3x8` for their vectors) and keep only what can't
  be laned one by one (the rays, table lookups without gathers, virtual calls).
- **Lanes moved by index**: a loop that copies values to other places one by one (a polygon's corners beside their
  neighbours, `values[(i + offset) % count]`; a table's entries per lane). MUST be a `gather` by an index vector
  (`aroundLanes`: 13 % of the Light Shapes scene; `SpecularAlbedo::schlick` for 8 cosines), the indices computed in
  `Int8` lanes and kept inside the table also for lanes that aren't used or hold no number.
- **Lane buffers**: a vector `store`d into an `alignas(YMM_ALIGNMENT) Float name[8]` only so that `name[lane]` can be
  read later (a loop that traces its rays one by one and computes a block of 8 samples every eighth iteration). MUST
  stay the vector: the `Float8` (or `UInt8_32`) declared before the loop, assigned per block and read as `v[lane]`;
  `x1(...)` for lane 0 of an 8-lane call for one value; a `Float8` per block (`blocks[i / 8][i % 8]`) where several
  blocks are kept. A scalar test per lane is the bits of one mask per block (`isNegative(mask)`, of the same
  comparison: `!(x > 0)` is not `x <= 0` for NaN), a flag per lane a loop over the mask's bits (`sampleSphereLight`,
  `traceGlossyReflection`, `FacetEmitter::viewFrom`).

What vectorizing must not do, each seen in a measurement:

- A `select` in place of a branch that skips a division, a root or a transcendental for most inputs: the select pays
  for it every time (`spectral::limitPeak`: 1.5 ns against 0.6 ns). Keep the branch and name the measurement in a
  comment.
- A vector function for a single value (`pow` of one sub-sample takes twice the scalar one's time), or lanes filled
  through memory in smaller pieces than they are read in (the store isn't forwarded: build the vector in registers).
- Selects in every step of a loop for what a lookup after it gives (the spot hull's wall normals: three selects per
  plane cost 4 % of the Spot Reflectors scene; the planes' indices are selected, the normals gathered by them once),
  or a horizontal minimum with a mask for what is as a rule one hit lane (the mesh's nearest hit of a block: 190
  cycles per ray against 173).
- Change an image's bytes unasked: a new FMA (`multiplyAdd` where the code had `a * b + c`), another order of
  additions or `x * rcp` for `x / y` round differently. Keep the operations where Whitted renders must stay
  byte-identical, or compare the renders within rounding and say so.

Measure a rewrite that isn't obviously free (the old and the new variant as local copies in a temporary test of the
test DLL, the best of several rounds, in alternating order, every result in a checksum): one that is slower doesn't
go in, one that gains nothing can stay for the style. The scalar fallback that evidence supports gets a comment with
the numbers.
