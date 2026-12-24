#pragma once

#include "../../../common/ImageChannel.h"

#include <vectorization.h>

#include <optional>
#include <string>

namespace raytracer
{
    // A material as a mesh's file describes it (an OBJ file's material library): the statements' values as written,
    // for the scene to make its materials of (scenemodel's materialOfMesh). Colours are linear RGB.
    struct MeshMaterial
    {
        // newmtl
        std::string name;

        // Kd: the diffuse colour; map_Kd: an image in its place (the file's name as written)
        vectorization::Float3 diffuse{
            static_cast<vectorization::Float>(0.8), static_cast<vectorization::Float>(0.8),
            static_cast<vectorization::Float>(0.8)
        };
        std::string diffuseTexture;

        // Ks: the specular colour
        vectorization::Float3 specular{};

        // Ke: what it emits; map_Ke: an image in its place
        vectorization::Float3 emission{};
        std::string emissionTexture;

        // Ns: the specular exponent, 0 to 1000
        std::optional<vectorization::Float> shininess;

        // Ni: the refraction index
        std::optional<vectorization::Float> ior;

        // d (or 1 - Tr): 1 is opaque
        vectorization::Float opacity{vectorization::One<vectorization::Float>()};

        // illum: the illumination model (2: diffuse and specular; 4, 6, 7 and 9: glass)
        int illumination{2};

        // Pr and Pm (the PBR extension): the roughness and how metallic it is, 0 to 1; map_Pr: an image for the
        // roughness
        std::optional<vectorization::Float> roughness;
        std::optional<vectorization::Float> metallic;
        std::string roughnessTexture;
        // the image's channel the roughness is in (-imfchan; All: as the image is)
        ImageChannel roughnessChannel{ImageChannel::All};

        // map_d: an image of the opacity, which cuts the facets out where it is below a half (leaves as cards), and
        // its channel (-imfchan; All: the image's alpha where it has one that isn't 1 everywhere, else its grey)
        std::string opacityTexture;
        ImageChannel opacityChannel{ImageChannel::All};

        // map_Bump, bump or norm: a normal map in the facets' tangent space (as Blender and glTF have them: x along
        // u, y along v, z out of the surface), and how much it bends the normals (-bm; 1: as the image tells)
        std::string normalTexture;
        vectorization::Float normalStrength{vectorization::One<vectorization::Float>()};
    };
}
