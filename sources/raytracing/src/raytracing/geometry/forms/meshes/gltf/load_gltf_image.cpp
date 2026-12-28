#include "raytracing/geometry/forms/meshes/gltf/load_gltf_image.h"

#include "GltfFile.h"

#include <exception>

namespace raytracer
{
    using namespace vectorization;

    bool loadGltfImage(
        const std::string& filename, const ASizeT image, const std::string& imageFolder,
        std::vector<unsigned char>& bytes, std::string& error
    )
    {
        bytes.clear();
        try
        {
            auto gltf = GltfFile::open(filename, error);
            if (!gltf)
            {
                return false;
            }
            const auto* const described = gltf->element("images", image);
            if (!described)
            {
                error = "it has no image " + std::to_string(image);
                return false;
            }
            if (const auto view = GltfFile::count(*described, "bufferView"))
            {
                return gltf->readView(*view, bytes, error);
            }
            if (const auto uri = GltfFile::string(*described, "uri"))
            {
                return gltf->readUri(*uri, imageFolder, bytes, error);
            }
            error = "its image " + std::to_string(image) + " has no data";
        }
        catch (const std::exception& failure)
        {
            error = failure.what();
        }
        return false;
    }
}
