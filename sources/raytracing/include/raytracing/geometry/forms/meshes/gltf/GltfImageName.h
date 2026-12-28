#pragma once

#include <vectorization.h>

#include <optional>
#include <string>
#include <string_view>

namespace raytracer
{
    // How an image of a glTF file is named where a texture's file name stands (a mesh's materials, a scene's channels):
    // the file's name in data/meshes, a # and the image's index in the file, "chair.glb#2"
    struct GltfImageName
    {
        std::string file;
        vectorization::ASizeT image{};

        [[nodiscard]] std::string text() const;

        // The parts of such a name; nullopt for any other
        [[nodiscard]] static std::optional<GltfImageName> of(std::string_view name);

        // Whether the name is that of a glTF file: it ends in .gltf or .glb (any case)
        [[nodiscard]] static bool isGltfFile(std::string_view name) noexcept;
    };
}
