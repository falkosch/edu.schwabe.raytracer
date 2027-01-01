#include "raytracing/geometry/forms/meshes/gltf/load_gltf_image.h"

#include "GltfFile.h"

#include <exception>
#include <filesystem>
#include <mutex>
#include <optional>

namespace raytracer
{
    using namespace vectorization;

    namespace
    {
        // The file asked for last, as it was then
        struct KeptFile
        {
            std::string name;
            std::uintmax_t size{};
            std::filesystem::file_time_type time;
            std::optional<GltfFile> file;
        };

        std::mutex keptMutex;
        // NOLINTNEXTLINE(cppcoreguidelines-avoid-non-const-global-variables)
        KeptFile kept;

        // The kept file if it is this one and as it was, else this one opened; nullptr, with the reason, where it
        // doesn't open. Under keptMutex
        [[nodiscard]] GltfFile* keptFile(const std::string& filename, std::string& error)
        {
            std::error_code failure;
            const auto size = std::filesystem::file_size(filename, failure);
            const auto time = failure ? std::filesystem::file_time_type{}
                                      : std::filesystem::last_write_time(filename, failure);
            if (!failure && kept.file && kept.name == filename && kept.size == size && kept.time == time)
            {
                return &*kept.file;
            }
            kept = KeptFile{};
            auto opened = GltfFile::open(filename, error);
            if (!opened || failure)
            {
                if (opened)
                {
                    error = "it doesn't open";
                }
                return nullptr;
            }
            kept = KeptFile{filename, size, time, std::move(opened)};
            return &*kept.file;
        }
    }

    void releaseGltfImageFile()
    {
        const std::scoped_lock lock{keptMutex};
        kept = KeptFile{};
    }

    bool loadGltfImage(
        const std::string& filename, const ASizeT image, const std::string& imageFolder,
        std::vector<unsigned char>& bytes, std::string& error
    )
    {
        bytes.clear();
        try
        {
            const std::scoped_lock lock{keptMutex};
            auto* const gltf = keptFile(filename, error);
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
