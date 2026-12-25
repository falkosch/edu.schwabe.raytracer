# Textured 3D models: OBJ files with their materials

## Motivation

An object's mesh may be a Wavefront OBJ file with its material library, rendered with the file's texture coordinates,
normals and materials: `DONE/scene-textured-models.md` (the parsers, the mesh, PNG and JPEG textures, the scene
model's replacements, the Interior scene's models, the measurements; cutouts, normal maps, roughness images by a
channel of an image, a file's material in the explorer). Open is what the models of asset libraries need beyond
that.

## Open points

- **Metalness images**: glTF packs the metalness in blue of the image that has the roughness in green. A texture
  channel picks a channel of an image now (`ChannelModel::imageChannel`), but a material is a metal or it isn't
  (`MaterialType`): a metalness per texel needs a mix of two materials' channels by a third (the diffusion towards
  black, the specular from the coat's F0 towards the colour). The models take their images' means, `Pm`; `map_Pm`
  isn't read.
- **Cutouts of the larger models**: `fern_02`, `shrub_02` and `pine_sapling_small` of Poly Haven would convert as
  `potted_plant_02` did (`tools/make_interior_models.py`); the larger trees (`fir_tree_01`, 7.8 M facets) were left
  out for their size. A closed mesh's spans (a CSG operand) and a form light's facets know no cutouts.
- **Tangents**: a normal map bends by the facet's own tangents, not by the vertices' averaged ones (MikkTSpace) a
  baker used: the same on flat parts, a facet's step apart where the texture coordinates bend over a curved surface.
  No model tried shows it.
- **glTF files** directly, without the way through Blender.
- **Memory:** an 8-bit image kept as four floats per texel (16 MB per 1k image), see
  `DONE/resources-cache-eviction.md`; the facets, see `DONE/geometry-mesh-memory-footprint.md`. The Interior scene's
  peak is 784 MB of private bytes (542 MB before the roughness images and the potted plant): the models' 23 colour and roughness
  images at 1k are 368 MB, of which the nine roughness images, read for one channel, are 144 MB (a byte per texel
  would be 9 MB); the 14 normal maps and the cutout mask, kept as bytes, are 57 MB. The images' mip levels
  (`DONE/rendering-texture-minification.md`) add a third to theirs: the peak was 787 MB before them and is 938 MB with
  them, so images as bytes would save that much more.

## Not in this item

- Texture filtering under minification: `DONE/rendering-texture-minification.md`. Cutouts and normal maps sample between
  four texels as the colours do: leaves far away flicker as their colours do.
