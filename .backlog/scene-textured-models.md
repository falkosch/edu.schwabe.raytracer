# Textured 3D models: OBJ files with their materials

## Motivation

An object's mesh may be a Wavefront OBJ file with its material library, rendered with the file's texture coordinates,
normals and materials: `DONE/scene-textured-models.md` (the parsers, the mesh, PNG and JPEG textures, the scene
model's replacements, the Interior scene's models, the measurements). Open is what the models of asset libraries
need beyond that.

## Open points

- **Cutouts** (`map_d`, glTF's alpha mask): leaves and needles as cards. Four of the fourteen models tried need them
  (Poly Haven's `potted_plant_02`, `fern_02`, `shrub_02`, `pine_sapling_small`) and were left out; the larger trees
  (`fir_tree_01`, 7.8 M facets) too, for their size.
- **Normal maps** (`map_Bump`, `norm`): every one of these models comes with one; without it leather and fabric are
  as smooth as their facets.
- **Roughness and metalness images**: `map_Pr` reads an image of its own, glTF packs the roughness in green and the
  metalness in blue of one image (and Blender's exporter writes no `map_Pr` for it). A channel to pick in a texture
  channel would do; the models take their images' means for now.
- **glTF files** directly, without the way through Blender.
- **Memory:** an 8-bit image kept as four floats per texel (16 MB per 1k image), see `resources-cache-eviction.md`;
  the facets, see `DONE/geometry-mesh-memory-footprint.md`. The Interior scene's peak is 542 MB, 246 MB before its
  models: twelve 1k images are 200 MB, the meshes' 232000 facets the rest (41 MB less since that item).
- **The explorer** shows a file's material that isn't replaced by its type alone, not its values.

## Not in this item

- Texture filtering under minification: `rendering-texture-minification.md`.
