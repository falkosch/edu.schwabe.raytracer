# Textured 3D models: OBJ and glTF files with their materials

Moved from `.backlog/scene-textured-models.md` in two rounds: OBJ files with their images, normal maps and cutouts, then
what was open after them (metalness images, tangents, the cutouts' other users, larger plants, glTF files). The images'
memory is an item of its own, `.backlog/rendering-packed-textures.md`, the facets' is
`geometry-mesh-memory-footprint.md`, filtering under minification `rendering-texture-minification.md`.

## Motivation

A mesh is an OFF file: positions and triangles, one material for the whole object, texture coordinates the mesh
computes for itself (a sphere's around its center). Models as they come from modelling tools and asset libraries
(furniture, plants, props) have several materials, texture coordinates of their own, vertex normals with hard and
soft edges and image textures in PNG or JPEG. The Interior scene (`interior`) shows the gap: its sofas are round
boxes, its trees stacked cones.

Goal: an object's mesh may be a Wavefront OBJ file with its material library (MTL), rendered with the file's texture
coordinates, normals and materials.

## Scope

### 1. Image textures in PNG and JPEG

- `Resources::getTexture` and `getLinearTexture` take `.png`, `.jpg` and `.jpeg` names (WIC decodes them already:
  `loadPNG`), display-encoded as a `.ppm` is. The alpha channel is dropped.

### 2. OBJ and MTL files

- `parseOBJ`: `v`, `vt`, `vn`, `f` (polygons as fans, negative indices, `v`, `v/vt`, `v//vn`, `v/vt/vn`), `usemtl`,
  `mtllib`, `s`; `o` and `g` are skipped. Errors as `parseOFF` reports them.
- `parseMTL`: `newmtl`, `Kd`, `Ks`, `Ke`, `Ns`, `Ni`, `d` / `Tr`, `illum`, `map_Kd`, `map_Ke`, and the PBR
  extension's `Pr`, `Pm`, `map_Pr` (what Blender writes). Other statements are skipped.

### 3. The mesh

- Texture coordinates per facet from `vt` (the mesh's own spherical ones where a facet has none), normals from `vn`
  (computed ones where a facet has none: flat without a smoothing group, smoothed within one), a material number per
  facet from `usemtl`, which the hit carries (`FacetIntersection::material`, as CSG operands' materials do).
- A facet whose `vn` point to the other side than its corners' order is turned around.
- `Resources::getMesh` loads `meshes/<name>` as an OBJ file where the name ends in `.obj`.

### 4. The scene model

- A mesh form names an OBJ file with its extension (`"name": "sofa.obj"`). Its file's materials become the object's
  materials by the hit's material number, the object's own material the one of the facets without `usemtl`.
- The materials as `MaterialModel`s (plastic, metal, dielectric, emissive, by the MTL's values), an override per
  material name in the scene file and the explorer.
- The explorer lists `.obj` files among the meshes.

### 5. The Interior scene

- Furniture and trees as models (CC0 assets, credited in the README) in place of round boxes and lathes.

### 6. Measure

- The three check renders byte-identical (no mesh of theirs has materials), the mesh hits' cost in paired runs
  (Showcase, Meshes), the Interior scene before and after.

## Result

Scope 1 to 6 are implemented.

- **Files:** `parseOBJ` and `parseMTL` beside `parseOFF` (sharing `nextLine`, `takeNumber`, `takeWord`),
  `Mesh::loadFromObjFile`, `MeshMaterial`; `Bitmap::loadJPEG` beside `loadPNG` (`loadCodedImage`: WIC, a file only of
  the format its name tells); `Resources::getMesh` and `getTexture` by the names' extensions.
- **Scene model:** `ObjectModel::meshMaterials` (scene files: an object's `"materials": {name: material}`),
  `materialOfMesh` (an MTL material as a `MaterialModel`), `SceneCompiler::numberedMaterials`, the explorer's "File's
  materials" with a "Replaced" tick per material.
- **Assets:** nine models of Poly Haven (CC0: a sofa, an armchair, an ottoman, pillows, a side table, two vases, a
  money tree, a fir sapling of 157402 facets) converted in Blender by `tools/make_interior_models.py` (glTF at 1k to
  OBJ, MTL and the colour images; a material's roughness and metalness the means of its glTF texture), 29 MB of
  files. Meshes and textures are files of the repository since (80 MB, 28 MB deflated), in place of `data.zip`, of
  which every change kept a whole new archive in the history. The Interior scene (`tools/make_interior_scene.py`):
  604 objects, the forest 260 firs of the one mesh.
- **Tests:** the parsers, the mesh (file coordinates, normals, turned facets, smoothing groups, materials in nearest
  and any hits and through the KD-tree, facets without area, files that don't read), the resources (PNG, JPEG, OBJ by
  name), `materialOfMesh`, the compiler (file materials, a replacement in place), scene files and schema, the
  explorer's widgets. 5533 tests pass in `release`, `high-precision` and `clang-release`.

### Measured

- The Cornell box, Lighting, Showcase and Meshes: byte-identical, the same counters. A mesh's hit checks once per
  ray whether its facets name materials. Paired runs against the state before (10 rounds, CPU time of the trace):
  Showcase 0.997 (median; mean 0.995), Cornell box 0.996 (0.992), Meshes 1.009 (1.011, rounds from 0.87 to 1.18:
  a render of 0.2 s). No cost that shows.
- Loading: the fir's OBJ file (18 MB, 157402 facets) in 0.3 s, the other eight models with their ten 1k JPEG images
  in 0.4 s together.
- The Interior scene, with the models against round boxes and lathes: the preview 3.2 s for 2.5 s (75 s CPU for 58),
  the full render 57 s for 38 s; 52 M shadow rays for 51 M, 553 M node visits. Its noise between two seeds 40 %
  undenoised (45 %) and 16 % denoised (12 %: the firs' needles are finer than a pixel). Peak memory 542 MB for
  246 MB: twelve 1k images as four floats per texel are 200 MB, the meshes' 232000 facets the rest.

## Cutouts, normal maps, roughness images, the file's material in the explorer

The open points as they were:

- **Cutouts** (`map_d`, glTF's alpha mask): leaves and needles as cards. Four of the fourteen models tried need them
  (Poly Haven's `potted_plant_02`, `fern_02`, `shrub_02`, `pine_sapling_small`) and were left out; the larger trees
  (`fir_tree_01`, 7.8 M facets) too, for their size.
- **Normal maps** (`map_Bump`, `norm`): every one of these models comes with one; without it leather and fabric are
  as smooth as their facets.
- **Roughness and metalness images**: `map_Pr` reads an image of its own, glTF packs the roughness in green and the
  metalness in blue of one image (and Blender's exporter writes no `map_Pr` for it). A channel to pick in a texture
  channel would do; the models take their images' means for now.
- **The explorer** shows a file's material that isn't replaced by its type alone, not its values.

### Resolution

- **MTL:** `parseMTL` reads `map_d`, `map_Bump` / `map_bump` / `bump` / `norm` and the options `-imfchan` (`map_Pr`,
  `map_d`: `ImageChannel`) and `-bm` (the normal map's strength) into `MeshMaterial`.
- **Cutouts and normal maps are the mesh's shape**, not a material's: `Mesh::setCutout` (`CutoutMask`, a byte per
  texel, cut out below an opacity of a half between four texels) and `setNormalMap` (`NormalMap`, four bytes per
  texel), per material of the file, by the facets' own texture coordinates, whatever replaces the material.
  `Resources::getMesh` loads them (`loadCodedImage` with its alpha; PNG or JPEG in `data/textures`). The leaf loops
  ask the mask of each hit nearer than the nearest so far (nearest and any hits: no shadow of what is cut out); a
  nearest hit's smooth normal is bent with the facet's tangents (`NormalMap::bend`), an any hit's isn't.
- **A texture channel's channel:** `ChannelModel::imageChannel` (`"channel": "red" | "green" | "blue"` in scene
  files, "Channel" in the explorer), compiled to an `HDRImageChannelShader`; `materialOfMesh` gives `map_Pr
  -imfchan g` to the roughness. A metalness per texel: the second round below.
- **The explorer** draws a file's material that isn't replaced with its values, not editable, and notes the cutouts
  and the normal map the mesh took from it (`CompiledObjectInfo::meshMaps`).
- **Assets:** `tools/make_interior_models.py` writes `norm`, `map_Pr -imfchan g` where a roughness image's values
  spread by 0.05 or more (nine of fourteen materials; the mean elsewhere) and `map_d` (the asset's alpha map: Poly
  Haven's glTF files mask by a JPEG colour image, which has no alpha). A tenth model, `potted_plant_02` (69806
  facets, its leaves cards), stands on the Interior scene's bench. 14 normal maps, 9 roughness images, 1 alpha map:
  12 MB of model images for 4 MB.
- **Tests:** the parser's statements and options, `BilinearTexels`, `CutoutMask`, `NormalMap`, the mesh's cutouts
  and bends with and without a tree (nearest and any hits), the resources' maps (PNG, JPEG, opaque, missing),
  `HDRImageChannelShader`, the channel in the model, the scene files, the schema and the compiler, `meshMaps`, the
  explorer's rows. 1278, 278 and 65 tests pass in `release` and `high-precision`; `clang-release` builds.

### Measured

- The Cornell box, Lighting and Showcase: byte-identical, the same counters. Paired runs against the state before
  (8 rounds, CPU time of the trace): Showcase 0.990 (median; mean 0.997), Meshes 0.976 (0.991), Cornell box 1.000
  (0.999): a mesh without maps takes one more branch per leaf and none per hit.
- The Interior scene, the build before against this one on the same files (the build before reads the colours and
  roughness images, no maps): 1.015 of the CPU time (median of 6 paired rounds; 1.039 with the bend at any hits
  too). The preview 3.3 to 3.9 s as before, 51.7 M shadow rays for 50.8 M and 10267 records for 10064 (the plant).
  Peak private bytes 784 MB for 542 MB: see `.backlog/rendering-packed-textures.md`.

## Metalness images, tangents, the cutouts' other users, larger plants, glTF files

The second round, what the models of asset libraries needed beyond the first:

- **Metalness images**: glTF packs the metalness in blue of the image that has the roughness in green. A material was
  a metal or it wasn't (`MaterialType`), the models took their images' means, `Pm`, and `map_Pm` wasn't read.
- **Cutouts of the larger models**: `fern_02`, `shrub_02` and `pine_sapling_small` of Poly Haven. A closed mesh's
  spans (a CSG operand) and a form light's facets knew no cutouts.
- **Tangents**: a normal map bent by the facet's own tangents, not by the vertices' averaged ones (MikkTSpace) a baker
  used: the same on flat parts, a facet's step apart where the texture coordinates bend over a curved surface.
- **glTF files** directly, without the way through Blender.

### Resolution

- Metalness: an eleventh channel of the raytracer's materials (`ObjectShader::Material::metalness`, null in most: one
  branch per hit), glTF's mix within one material: the F0 is specular (1 - m) + diffusion m, the diffusion keeps 1 - m
  of itself, per wavelength. In the scene model a plastic's `metalness` (0 to 1) and the channel `metalness`, which
  takes an image's channel as the roughness does; the explorer shows both where they have an effect. `parseMTL` reads
  `map_Pm` with its `-imfchan`. An OBJ material with a `Pm` between 0 and 1 is a plastic of that metalness now (a metal
  from 0.5 on before). `make_interior_models.py` writes `map_Pm -imfchan b` where the image's values spread by 0.1 or
  more: the side table's and the brass vase's.
- Tangents: `computeTangents` as MikkTSpace has them (the facets around a corner that agree in position, normal,
  texture coordinates and side, weighted by their angles), kept per facet corner (`FacetTangents`) for meshes with a
  normal map alone; a glTF file's own are taken as they are. `NormalMap::bend` takes the tangent interpolated at the
  hit, the bitangent is the cross product times the side.
- Cutouts in CSG: a closed mesh's spans keep the crossings in a cut-out part and mark them (`SpanBound::cutOut`):
  inside and outside stay what they are, the CSG node or layer shows no surface there and the ray goes on.
- Cutouts on form lights: the light's facets are what the cutouts leave (`Mesh::getCoveredFacets`, `addCoveredParts`:
  a facet's quarters, again and again, along the outline), so its area, its power and its shadow rays' points are the
  leaves'. A mesh cut out whole is no light.
- The three plants (one variant each: 2384, 9234 and 142506 facets), converted with their alpha maps; 45 ferns, 12
  shrubs and 14 young pines stand before the Interior scene's glass. `fir_tree_01` stays out for its size: 7.8 M
  facets, an OBJ file far above the repository's 50 MB per file.
- glTF: `Resources::getMesh` takes `.gltf` and `.glb` files (`Mesh::loadFromGltfFile`, `loadGltf`), read by the
  project's own code over Boost.JSON: buffers beside the file, inside it or as data URIs, node transforms, every
  accessor type (interleaved, normalized, sparse), lists, strips and fans, the files' tangents, the metallic-roughness
  materials with their images (`<file>#<index>` in texture names), alpha modes, `KHR_texture_transform`,
  `KHR_mesh_quantization`, `KHR_materials_emissive_strength`, `KHR_materials_ior`, `KHR_materials_transmission`. Left
  out, with a warning in the log: skins, morph targets, vertex colours, points and lines, blending (a cutout at a
  half), other extensions. Compressed files (Draco, meshopt) and WebP or Basis images don't load, with the reason in
  the log. A file is checked as it is read: offsets, sizes, counts, indices.
- The plants go through Blender all the same: Poly Haven's glTF files name colour images without an alpha, their alpha
  maps are files of their own that glTF has no place for.

### Measured

- The Cornell box, Light Colors and Studio byte-identical, with the same counters. Paired runs (CPU time of the trace,
  new per old, four threads each on P-cores of their own, previews):

  | Scene                               | Ratio | Standard error | Rounds |
  |-------------------------------------|-------|----------------|--------|
  | Cornell box                         | 1.006 | 0.010          | 8      |
  | Studio                              | 1.005 | 0.021          | 6      |
  | Forms (CSG)                         | 0.992 | 0.009          | 8      |
  | Forms, full render                  | 1.009 | 0.022          | 2      |
  | Textures                            | 0.992 | 0.011          | 4      |
  | Interior as it was (normal maps)    | 1.003 | 0.018          | 4      |
  | Mesh Lights                         | 1.007 | 0.025          | 4      |
  | Form Lights                         | 0.993 | 0.019          | 4      |

- A sampling profile (previews): the normal maps, cutouts and `ObjectShader::shade` together below 0.5 % of the
  Interior's samples, the CSG code about 2 % of Forms' and 4 % of Mesh Lights' (as a whole, not what the cutouts add),
  the normal maps and `shade` about 2 % of a glTF model whose every hit has a metalness and a normal map (Forms and
  the model by 600 and 800 samples only).
- The Interior scene as it was, by the old and the new code: 12.6 % of the pixels differ, 0.6 % by more than 8 of 255
  (the normal maps' tangents, the metalness of the table and the vase), the mean the same within 0.002.
- With the undergrowth: 676 objects for 605, 11 % more node visits, no difference in CPU time that single runs show.
- The tangents take 48 bytes per facet (96 in double precision), in meshes with a normal map only.
- Khronos' sample models by eye: Damaged Helmet, Metal Rough Spheres, Box Textured, Normal Tangent Mirror Test,
  Orientation Test, Alpha Blend Mode Test, Simple Sparse Accessor: their images the right way up, the metalness and
  roughness of the spheres in order, mirrored normal maps bent as the geometry beside them, the cutoffs at their marks.
- Tests: 1434 of the raytracing library, 302 of the scene model, 88 of the UI, with MSVC (single and double precision)
  and clang-cl.

## Commits

- `3cf10972` cleanup: the meshes and textures are files of the repository, data.zip is gone: every change of the archive
  kept a whole new copy of it in the history (14 MB, 28 MB with the models to come), and a clone had to be unpacked
  before the app and the tests ran. The archive's 70 files as they were, byte for byte (data/.gitattributes: no line
  ending conversion, teapot_honey.off has CRLF line ends), and teapot_honey.blend, that mesh's source; data/.gitignore
  ignores the images and logs the app writes into data/, not the two folders' files
- `50cc2c63` feat: textured 3D models: a mesh may be a Wavefront OBJ file with its material library. parseOBJ (v, vt,
  vn, f with polygons as fans and negative indices, usemtl, mtllib, s) and parseMTL (newmtl, Kd, Ks, Ke, Ns, Ni, d / Tr,
  illum, map_Kd, map_Ke and the PBR extension's Pr, Pm, map_Pr) beside parseOFF, sharing nextLine, takeNumber and
  takeWord. Mesh::loadFromObjFile keeps the file's texture coordinates (the mesh's own spherical ones for the facets
  without), its normals (computed for the facets without: flat, or smoothed within their smoothing group; a facet whose
  normals point to the other side than its corners' order is turned around) and a material number per facet, which the
  hits carry (FacetIntersection::material, as a CSG form's operands do; meshes without materials leave it alone, one
  check per ray). Resources::getMesh loads a name that ends in .obj so, getTexture PNG and JPEG images (Bitmap::loadJPEG
  beside loadPNG, loadCodedImage: WIC, a file only of the format its name tells). Scene model: an MTL material as a
  MaterialModel (materialOfMesh), an object's "materials" in scene files replace its file's by their names
  (ObjectModel::meshMaterials, SceneCompiler::numberedMaterials), the explorer lists OBJ files and a file's materials,
  each with a "Replaced" tick. Nine CC0 models of Poly Haven for the Interior scene (a sofa, an armchair, an ottoman,
  pillows, a side table, two vases, a money tree, a fir sapling of 157402 facets) with their colour images, converted in
  Blender by tools/make_interior_models.py, credited in the README. The Cornell box, Lighting, Showcase and Meshes
  byte-identical with the same counters, their CPU times within 1 % in paired runs
- `c44c63cc` feat: the Interior scene: a dark living room in the woods, its glass front to a forest of 260 firs (one
  mesh they share, the far ones in plain paler colours in place of fog) under a hazy physical sky; weathered boards over
  an open fire, a long black bench with a television, a wall of boards and dark tiles under a grazing strip, a table of
  polished black marble, leather sofas, armchairs, an ottoman, pillows, a side table, vases and a potted plant as
  textured models on a rug, a floor lamp with a brass-lined housing and five photometric downlights in a ceiling slot.
  604 objects, 8 lights, written by tools/make_interior_scene.py, its wood, marble and rug textures by
  tools/make_interior_textures.py. The test scene for portals: the sky comes in through the glass alone, 40 M of a
  preview's 52 M shadow rays are blocked (3.2 s as a preview, 57 s as a full render). Its screenshot among the README's
  showcases
- `2e6af52b` feat: cutouts, normal maps and roughness images of OBJ models: parseMTL reads map_d, map_Bump / bump / norm
  and the options -imfchan and -bm. Cutouts and normal maps are the mesh's shape, whatever material replaces the file's:
  Mesh::setCutout (CutoutMask, a byte per texel, cut out below an opacity of a half between four texels; the leaf loops
  ask it of each hit nearer than the nearest so far, nearest and any hits) and setNormalMap (NormalMap, four bytes per
  texel; a nearest hit's smooth normal bent with the facet's tangents, an any hit's not), loaded by Resources::getMesh
  (loadCodedImage with its alpha). A texture channel takes one channel of its image (ChannelModel::imageChannel,
  "channel" in scene files, HDRImageChannelShader): map_Pr -imfchan g, glTF's packed roughness. The explorer shows a
  file's material that isn't replaced with its values, not editable, and the maps the mesh took from it
  (CompiledObjectInfo::meshMaps). The Cornell box, Lighting and Showcase byte-identical with the same counters,
  Showcase, Meshes and the Cornell box 0.99, 0.98 and 1.00 of their CPU time in paired runs
- `d9938199` feat: the Interior scene's models with their normal maps, roughness images and cutouts:
  make_interior_models.py writes norm, map_Pr -imfchan g where a roughness image's values spread by 0.05 or more, and
  map_d (the asset's alpha map; Poly Haven's glTF files mask by a JPEG colour image without alpha). A potted plant with
  leaves as cards (potted_plant_02 of Poly Haven, CC0, 69806 facets) on the bench. The scene takes 1.5 % more CPU time
  with the maps (paired runs), its peak 784 MB of private bytes for 542 MB (the roughness images as four floats per
  texel)
- `1fbabcc9` feat: glTF files, metalness images, averaged tangents, and cutouts in CSG forms and form lights
- `7ab278f7` feat: the Interior scene's undergrowth: ferns, shrubs and young pines before the glass, metalness images on
  the side table and the brass vase
