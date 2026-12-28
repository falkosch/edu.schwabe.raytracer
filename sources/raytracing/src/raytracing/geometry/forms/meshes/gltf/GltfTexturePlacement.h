#pragma once

#include <vectorization.h>

namespace raytracer
{
    // Where a glTF material's image lies on a surface: the primitive's set of texture coordinates it takes
    // (TEXCOORD_n), and how they are moved (KHR_texture_transform)
    struct GltfTexturePlacement
    {
        vectorization::ASizeT set{};
        // the coordinates scaled, then turned by the angle (radians), then moved, with v downwards as glTF counts it
        double scaleU{1.0};
        double scaleV{1.0};
        double rotation{};
        double offsetU{};
        double offsetV{};

        [[nodiscard]] bool operator==(const GltfTexturePlacement&) const = default;

        // The texture coordinates of the file's (u, v in x and y), v upwards, as the meshes have them
        [[nodiscard]] vectorization::Float4 place(const vectorization::Float4& texCoords) const noexcept;
    };
}
