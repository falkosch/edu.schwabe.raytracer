#pragma once

#include "MaterialModel.h"
#include "MeshMaterialModel.h"

#include <raytracing/geometry/forms/meshes/Mesh.h>
#include <raytracing/geometry/forms/meshes/MeshMaterial.h>

#include <string>
#include <vector>

namespace scenemodel
{
    // The material a mesh file's material stands for (an OBJ file's material library, MTL):
    //   emissive    where it emits (Ke above 0, or an image map_Ke: the emittance channel): the colour Ke at its
    //               largest channel as 1, that channel the brightness
    //   dielectric  where it lets light through (d below 1, or illum 4, 6, 7 or 9): clear glass of the index Ni
    //   metal       where Pm is 1 or more: the colour Kd, or the image map_Kd as the specular channel
    //   matte       where Ks is 0 and neither Ns, Pr nor a Pm above 0 is given
    //   plastic     otherwise: the colour Kd, or the image map_Kd as the diffusion channel, under a coat of the F0
    //               of the index Ni; of the metalness Pm, or with an image map_Pm that image as the metalness channel
    //               (linear, a channel of it as the roughness's), whatever Pm is
    // The roughness is Pr, or without it 1 - sqrt(Ns / 1000) (what Blender writes Ns from), or 0.5; an image map_Pr
    // is the roughness channel (linear; one of its channels with -imfchan r, g or b). The cutouts (map_d) and the
    // normal map (map_Bump, norm) are no material's: the mesh's own, as its shape (raytracer::Mesh::setCutout,
    // setNormalMap, which Resources::getMesh loads). An index Ni of 1 or less is taken as 1.5. An image's name is the
    // file's name without its folders, in data/textures (.png, .jpg, .jpeg or .ppm).
    // A glTF file's material (MeshMaterial::gltf), by its metallic-roughness model, whose factors multiply its images:
    //   metal       where its metalness is 1 without an image: the base colour as the specular channel
    //   dielectric  where it lets light through (its opacity below 1): clear glass of its index
    //   plastic     otherwise: the base colour as the diffusion channel, the metalness, the F0 of its index
    // The roughness is the square of the file's (the GGX alpha). What it emits is the emittance channel of any of
    // these, added to what the surface reflects.
    [[nodiscard]] MaterialModel materialOfMesh(const raytracer::MeshMaterial& material);

    // The image in data/textures a mesh file's material names: the file's name without its folders; one of a glTF file
    // by its name (raytracer::GltfImageName) as it is
    [[nodiscard]] std::string meshTextureName(const std::string& written);

    // The materials of a mesh's file as the scene takes them, in the file's order (the hits name them from 1,
    // raytracer::FacetIntersection::material): what the file makes of each (materialOfMesh), or the replacement of
    // that name
    [[nodiscard]] std::vector<MeshMaterialModel>
    meshMaterials(const raytracer::Mesh& mesh, const std::vector<MeshMaterialModel>& replacements = {});
}
