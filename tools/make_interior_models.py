# Fetches the Interior scene's models from Poly Haven (polyhaven.com, all CC0) and converts them to what the raytracer
# reads: an OBJ file with its materials (data/meshes/<name>.obj and .mtl) and the materials' images in data/textures:
# the colour (map_Kd), the normal map (norm), the roughness and the metalness where they vary (map_Pr and map_Pm, the
# green and the blue of glTF's packed image) and, for a material glTF masks or blends, its opacity (map_d: leaves as
# cards): the asset's alpha map, a grey image of its own (Poly Haven's glTF files name a JPEG colour image, which has no
# alpha), else the colour image's alpha. Runs in Blender (its glTF importer, its OBJ exporter, numpy):
#
#   blender --background --python tools/make_interior_models.py -- <download directory> data
#
# A material's roughness and metalness are the means of its glTF texture where the image's values stay within
# ROUGHNESS_SPREAD and METALNESS_SPREAD of them (an image kept for the scene is 16 MB). The download directory keeps the
# glTF files (an empty directory of their own: they are another site's data); files that are there are not fetched
# again. In a Blender that is in use, the script removes what it imported, and nothing else.
import hashlib
import json
import os
import shutil
import sys
import urllib.request

import bpy
import numpy

# (the asset, the OBJ file's name, the endings of the objects' names that are taken: an asset may hold variants)
MODELS = [
    ("sofa_02", "sofa_02", None),
    ("modern_arm_chair_01", "modern_arm_chair_01", None),
    ("Ottoman_01", "ottoman_01", None),
    ("throw_pillows_01", "throw_pillows_01", None),
    ("side_table_01", "side_table_01", None),
    ("ceramic_vase_03", "ceramic_vase_03", None),
    ("brass_vase_02", "brass_vase_02", None),
    ("pachira_aquatica_01", "pachira_aquatica_01", ("_d",)),
    ("fir_sapling", "fir_sapling", ("_a",)),
    ("potted_plant_02", "potted_plant_02", None),
    ("fern_02", "fern_02", ("_b",)),
    ("shrub_02", "shrub_02", ("_c",)),
    ("pine_sapling_small", "pine_sapling_small", ("_a",)),
]
# the standard deviation of a roughness image from which the image is kept in place of its mean
ROUGHNESS_SPREAD = 0.05
# the same of a metalness image: bare metal beside paint or rust, not the noise of a surface that is all one of them
METALNESS_SPREAD = 0.1
AGENT = {"User-Agent": "obj-asset-fetch/1.0"}
ADDED = ("objects", "meshes", "materials", "images", "textures", "node_groups", "collections")


def fetched(url):
    return urllib.request.urlopen(urllib.request.Request(url, headers=AGENT), timeout=120).read()


# The asset's glTF file with its buffers and images at 1k, into <downloads>/<asset>/: the glTF file's path
def fetch(asset, downloads):
    target = os.path.join(downloads, asset)
    os.makedirs(target, exist_ok=True)
    listing = os.path.join(target, "files.json")
    if not os.path.exists(listing):
        with open(listing, "wb") as out:
            out.write(fetched("https://api.polyhaven.com/files/" + asset))
    entry = json.load(open(listing, encoding="utf-8"))["gltf"]["1k"]["gltf"]
    files = {asset + ".gltf": entry}
    files.update(entry.get("include", {}))
    for relative, item in files.items():
        parts = relative.replace("\\", "/").split("/")
        if not parts[0] or ".." in parts or ":" in relative:
            raise RuntimeError("a path outside the asset's directory: " + relative)
        fetch_file(item, os.path.join(target, *parts))
    return os.path.join(target, asset + ".gltf")


# A file of the asset's listing (its url and md5) at the path, unless it is there already
def fetch_file(item, path):
    os.makedirs(os.path.dirname(path), exist_ok=True)
    if not (os.path.exists(path) and hashlib.md5(open(path, "rb").read()).hexdigest() == item["md5"]):
        data = fetched(item["url"])
        if hashlib.md5(data).hexdigest() != item["md5"]:
            raise RuntimeError("the checksum differs: " + path)
        with open(path, "wb") as out:
            out.write(data)


# The asset's alpha map of a material at 1k (the listing's "<part>_alpha", the material "<asset>_<part>", or "Alpha",
# one for all), fetched beside the glTF file's images: its path, or None where the asset has none
def alpha_map(asset, material, folder):
    listing = json.load(open(os.path.join(folder, "files.json"), encoding="utf-8"))
    part = material[len(asset) + 1:] if material.lower().startswith(asset.lower() + "_") else material
    entry = (listing.get(part + "_alpha") or listing.get("Alpha", {})).get("1k", {}).get("png")
    if not entry:
        return None
    path = os.path.join(folder, "textures", "%s_alpha_1k.png" % material)
    fetch_file(entry, path)
    return path


# The mean and the standard deviation of each channel of an image as its bytes are (no colour space)
def channel_statistics(path):
    image = bpy.data.images.load(path, check_existing=False)
    image.colorspace_settings.name = "Non-Color"
    pixels = numpy.empty(image.size[0] * image.size[1] * 4, dtype=numpy.float32)
    image.pixels.foreach_get(pixels)
    bpy.data.images.remove(image)
    texels = pixels.reshape(-1, 4)
    return texels.mean(axis=0), texels.std(axis=0)


# The glTF file's materials: name -> what the MTL file tells of it (the images by their paths, None without)
def materials_of(asset, gltf_path):
    gltf = json.load(open(gltf_path, encoding="utf-8"))
    folder = os.path.dirname(gltf_path)

    def image_of(reference):
        if reference is None:
            return None
        source = gltf["textures"][reference["index"]]["source"]
        return os.path.join(folder, *gltf["images"][source]["uri"].split("/"))

    materials = {}
    for material in gltf.get("materials", []):
        pbr = material.get("pbrMetallicRoughness", {})
        roughness = pbr.get("roughnessFactor", 1.0)
        metalness = pbr.get("metallicFactor", 1.0)
        packed = image_of(pbr.get("metallicRoughnessTexture"))
        varies = metal_varies = False
        if packed:
            # as glTF packs them: the roughness in green, the metalness in blue
            means, deviations = channel_statistics(packed)
            varies = roughness * float(deviations[1]) >= ROUGHNESS_SPREAD
            metal_varies = metalness * float(deviations[2]) >= METALNESS_SPREAD
            roughness *= float(means[1])
            metalness *= float(means[2])
        normal = material.get("normalTexture")
        color = image_of(pbr.get("baseColorTexture"))
        masked = material.get("alphaMode", "OPAQUE") in ("MASK", "BLEND")
        alpha = alpha_map(asset, material["name"], folder) if masked else None
        materials[material["name"]] = {
            "color": color, "roughness": roughness, "metalness": metalness,
            # the image scales with the factor: only where that is 1 it is the roughness (the metalness) itself
            "roughness_image": packed if varies and pbr.get("roughnessFactor", 1.0) == 1.0 else None,
            "metalness_image": packed if metal_varies and pbr.get("metallicFactor", 1.0) == 1.0 else None,
            "normal": image_of(normal), "normal_scale": normal.get("scale", 1.0) if normal else 1.0,
            # cut out by the alpha map's grey, or by the colour image's alpha
            "opacity": alpha or (color if masked else None), "opacity_options": "" if alpha else "-imfchan m ",
        }
    return materials


def convert(asset, name, endings, downloads, data):
    gltf_path = fetch(asset, downloads)
    before = {kind: set(getattr(bpy.data, kind).keys()) for kind in ADDED}
    collection = bpy.data.collections.new("interior_models_" + name)
    bpy.context.scene.collection.children.link(collection)
    previous = bpy.context.view_layer.active_layer_collection
    bpy.context.view_layer.active_layer_collection = bpy.context.view_layer.layer_collection.children[collection.name]
    try:
        bpy.ops.import_scene.gltf(filepath=gltf_path)
        meshes = [o for o in bpy.data.objects if o.name not in before["objects"] and o.type == "MESH"]
        if endings:
            meshes = [o for o in meshes if o.name.endswith(endings)]
        meshes.sort(key=lambda o: o.name)
        bpy.ops.object.select_all(action="DESELECT")
        for mesh in meshes:
            mesh.select_set(True)
        bpy.context.view_layer.objects.active = meshes[0]
        used = sorted({slot.material.name for mesh in meshes for slot in mesh.material_slots if slot.material})
        triangles = sum(len(polygon.vertices) - 2 for mesh in meshes for polygon in mesh.data.polygons)
        # y up, as glTF has it and the scenes do
        obj_path = os.path.join(data, "meshes", name + ".obj")
        bpy.ops.wm.obj_export(
            filepath=obj_path, export_selected_objects=True, export_materials=True, path_mode="STRIP",
            export_triangulated_mesh=True, export_normals=True, export_uv=True, forward_axis="NEGATIVE_Z", up_axis="Y",
            export_object_groups=False, export_material_groups=False, export_smooth_groups=False, apply_modifiers=True,
        )
    finally:
        bpy.context.view_layer.active_layer_collection = previous
        for kind in ADDED:
            blocks = getattr(bpy.data, kind)
            for block in [block for block in blocks if block.name not in before[kind]]:
                if kind == "objects":
                    blocks.remove(block, do_unlink=True)
                else:
                    blocks.remove(block)

    # the materials as the raytracer reads them, in place of the exporter's
    described = materials_of(asset, gltf_path)
    with open(os.path.join(data, "meshes", name + ".mtl"), "w", encoding="utf-8", newline="\n") as mtl:
        mtl.write("# %s of Poly Haven (polyhaven.com/a/%s), CC0. " % (asset, asset))
        mtl.write("Written by tools/make_interior_models.py\n")
        def image_statement(statement, image, options=""):
            if image:
                mtl.write("%s %s%s\n" % (statement, options, os.path.basename(image)))
                shutil.copyfile(image, os.path.join(data, "textures", os.path.basename(image)))

        for material in used:
            told = described[material]
            mtl.write("\nnewmtl %s\nKd 0.8 0.8 0.8\nKs 0.5 0.5 0.5\nNi 1.5\n" % material)
            mtl.write("Pr %.3f\nPm %.3f\n" % (told["roughness"], told["metalness"]))
            image_statement("map_Kd", told["color"])
            image_statement("map_Pr", told["roughness_image"], "-imfchan g ")
            image_statement("map_Pm", told["metalness_image"], "-imfchan b ")
            image_statement("map_d", told["opacity"], told["opacity_options"])
            image_statement("norm", told["normal"], "" if told["normal_scale"] == 1.0 else "-bm %g " % told["normal_scale"])
    return "%-22s %7d triangles, %s" % (name, triangles, ", ".join(used))


def main(downloads, data):
    os.makedirs(os.path.join(data, "meshes"), exist_ok=True)
    os.makedirs(os.path.join(data, "textures"), exist_ok=True)
    return [convert(asset, name, endings, downloads, data) for asset, name, endings in MODELS]


if __name__ == "__main__":
    for line in main(*sys.argv[sys.argv.index("--") + 1:][:2]):
        print(line)
