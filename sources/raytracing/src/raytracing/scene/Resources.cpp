#include "raytracing/scene/Resources.h"
#include "../../stdafx.h"

#include "raytracing/common/HDRImage.h"
#include "raytracing/common/clamp_texels.h"
#include "raytracing/geometry/partitioning/treebalancer/ArithmeticMeanKDTreeBalancer.h"
#include "raytracing/geometry/partitioning/treebalancer/BruteForceSAHKDTreeBalancer.h"
#include "raytracing/geometry/partitioning/treebalancer/FixedIterationsSAHKDTreeBalancer.h"
#include "raytracing/geometry/partitioning/treebalancer/MaxAxisKDTreeBalancer.h"
#include "raytracing/geometry/partitioning/treebalancer/MedianKDTreeBalancer.h"
#include "raytracing/geometry/partitioning/treebalancer/ObjectSAHKDTreeBalancer.h"
#include "raytracing/geometry/partitioning/treebalancer/RotatingAxisKDTreeBalancer.h"
#include "raytracing/geometry/partitioning/treetraverser/NaiveKDTreeTraverser.h"
#include "raytracing/geometry/partitioning/treetraverser/WideKDTreeTraverser.h"
#include "raytracing/geometry/partitioning/treetraverser/VoxelizationKDTreeTraverser.h"

#include <logging.h>

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <ranges>
#include <string>

static const auto Log = logging::scope("Resources");

namespace raytracer
{
    namespace
    {
        // The extension of the name, in lower case
        [[nodiscard]] std::string extensionOf(const std::string& identifier)
        {
            auto extension = std::filesystem::path(identifier).extension().string();
            std::ranges::transform(extension, extension.begin(), [](const unsigned char c)
            {
                return static_cast<char>(std::tolower(c));
            });
            return extension;
        }

        using LinearLoader = std::unique_ptr<HDRImage> (*)(const std::string&);

        // The loader of a texture's scene-linear file by its extension, or none (a .ppm)
        [[nodiscard]] LinearLoader linearLoaderOf(const std::string& identifier)
        {
            const auto extension = extensionOf(identifier);
            if (extension == ".pfm")
            {
                return &HDRImage::loadPFM;
            }
            if (extension == ".hdr")
            {
                return &HDRImage::loadHDR;
            }
            if (extension == ".exr")
            {
                return &HDRImage::loadEXR;
            }
            return nullptr;
        }

        using BitmapLoader = std::unique_ptr<Bitmap> (*)(const std::string&);

        // The loader of an image the system decodes, by the name's extension (display-encoded, as a .ppm is); none
        // for other names
        [[nodiscard]] BitmapLoader codedImageLoaderOf(const std::string& identifier)
        {
            const auto extension = extensionOf(identifier);
            if (extension == ".png")
            {
                return &Bitmap::loadPNG;
            }
            return extension == ".jpg" || extension == ".jpeg" ? &Bitmap::loadJPEG : nullptr;
        }

        // The name of a .ppm texture without its extension, which the cache keys it by
        [[nodiscard]] std::string ppmNameOf(const std::string& identifier)
        {
            return extensionOf(identifier) == ".ppm" ? identifier.substr(0, identifier.size() - 4) : identifier;
        }
    }

    Resources::Resources()
        : meshTreeBalancer([]
        {
            // return std::make_unique<RotatingAxisKDTreeBalancer>();
            // return std::make_unique<MaxAxisKDTreeBalancer>();
            // return std::make_unique<MedianKDTreeBalancer>();
            // return std::make_unique<ArithmeticMeanKDTreeBalancer>();
            // return std::make_unique<FixedIterationsSAHKDTreeBalancer>(5);
            // return std::make_unique<BruteForceSAHKDTreeBalancer>();
            return std::make_unique<ObjectSAHKDTreeBalancer>();
        })
    {
        meshes["triangle"] = Mesh::buildTriangleMesh();
        meshes["plane"] = Mesh::buildPlaneMesh();
        meshes["cube"] = Mesh::buildCubeMesh();

        // revertedNormalsCheckList.push_back("meshes/cone.off");
        std::ranges::sort(revertedNormalsCheckList);
    }

    Resources::~Resources() = default;

    bool Resources::hasRevertedNormals(const std::string& identifier) const noexcept
    {
        return std::ranges::binary_search(revertedNormalsCheckList, identifier);
    }

    Mesh* Resources::getMesh(const std::string& identifier)
    {
        auto found = meshes.find(identifier);
        if (found == meshes.end())
        {
            const auto obj = extensionOf(identifier) == ".obj";
            const std::string file = obj ? "meshes/" + identifier : "meshes/" + identifier + ".off";
            found = meshes.find(file);

            if (found == meshes.end())
            {
                auto traverser = std::make_unique<WideKDTreeTraverser<FacetIntersection>>();
                // auto traverser = std::make_unique<NaiveKDTreeTraverser<FacetIntersection>>();
                // auto traverser = std::make_unique<VoxelizationKDTreeTraverser<FacetIntersection>>();

                auto newMesh =
                    obj ? Mesh::loadFromObjFile(file, std::move(traverser), meshTreeBalancer())
                        : Mesh::loadFromOffFile(
                              file, hasRevertedNormals(file), std::move(traverser), meshTreeBalancer()
                          );
                auto* ptr = newMesh.get();
                meshes[file] = std::move(newMesh);
                return ptr;
            }
        }
        return found->second.get();
    }

    void Resources::setMeshTreeBalancer(std::function<std::unique_ptr<const KDTreeBalancer>()> balancerFactory)
    {
        meshTreeBalancer = std::move(balancerFactory);
        for (const auto& mesh : meshes | std::views::values)
        {
            // a file that didn't load has no facets to build a tree over
            if (mesh->getFaceCount() > Zero<ASizeT>())
            {
                mesh->setTreeBalancer(meshTreeBalancer());
            }
        }
    }

    HDRImage* Resources::loadBitmap(
        const std::string& file, const std::string& cacheKey, const bool srgbColorConversion,
        std::unique_ptr<Bitmap> (*const loader)(const std::string&)
    )
    {
        if (const auto found = textures.find(cacheKey); found != textures.end())
        {
            return found->second.get();
        }
        const auto loadedBitmap = loader(file);
        if (!loadedBitmap)
        {
            // a texture named in a scene file that doesn't exist: the caller decides
            return nullptr;
        }

        auto image = std::make_unique<HDRImage>(*loadedBitmap, srgbColorConversion);
        auto* ptr = image.get();
        textures[cacheKey] = std::move(image);
        return ptr;
    }

    HDRImage* Resources::loadLinear(
        const std::string& file, std::unique_ptr<HDRImage> (*const loader)(const std::string&)
    )
    {
        if (const auto found = textures.find(file); found != textures.end())
        {
            return found->second.get();
        }
        auto image = loader(file);
        if (!image)
        {
            // a texture named in a scene file that doesn't exist: the caller decides
            return nullptr;
        }
        clampTexels(*image);
        auto* const loaded = image.get();
        textures[file] = std::move(image);
        return loaded;
    }

    HDRImage* Resources::getTexture(const std::string& identifier)
    {
        if (const auto loader = linearLoaderOf(identifier))
        {
            return loadLinear("textures/" + identifier, loader);
        }
        if (const auto coded = codedImageLoaderOf(identifier))
        {
            return loadBitmap("textures/" + identifier, identifier, true, coded);
        }
        const auto name = ppmNameOf(identifier);
        return loadBitmap("textures/" + name + ".ppm", name, true, &Bitmap::loadPPM);
    }

    HDRImage* Resources::getLinearTexture(const std::string& identifier)
    {
        if (const auto loader = linearLoaderOf(identifier))
        {
            return loadLinear("textures/" + identifier, loader);
        }
        if (const auto coded = codedImageLoaderOf(identifier))
        {
            return loadBitmap("textures/" + identifier, "linear:" + identifier, false, coded);
        }
        const auto name = ppmNameOf(identifier);
        return loadBitmap("textures/" + name + ".ppm", "linear:" + name, false, &Bitmap::loadPPM);
    }

    std::shared_ptr<const SpotGobo> Resources::getGobo(const std::string& identifier)
    {
        if (const auto found = gobos.find(identifier); found != gobos.end())
        {
            return found->second;
        }
        const auto bitmap = Bitmap::loadPPM("gobos/" + identifier + ".ppm");
        if (!bitmap)
        {
            // named in a scene file but missing: tried again when it comes up again
            return nullptr;
        }
        auto loaded = std::make_shared<const SpotGobo>(std::make_unique<const HDRImage>(*bitmap, true));
        gobos[identifier] = loaded;
        return loaded;
    }

    std::shared_ptr<const PhotometricProfile> Resources::getProfile(const std::string& identifier)
    {
        if (const auto found = profiles.find(identifier); found != profiles.end())
        {
            return found->second;
        }
        const auto read = [](const std::string& name) -> std::optional<std::string>
        {
            std::ifstream file("ies/" + name, std::ios::binary);
            if (!file)
            {
                return std::nullopt;
            }
            return std::string{std::istreambuf_iterator(file), std::istreambuf_iterator<char>()};
        };
        std::shared_ptr<const PhotometricProfile> loaded;
        if (const auto text = read(identifier + ".ies"))
        {
            // the tilt file by its name alone: the file may give a path on the computer that wrote it
            const auto tiltFile = [&](const std::string_view path)
            {
                const auto name = std::string{path.substr(path.find_last_of("/\\:") + One<ASizeT>())};
                auto data = read(name);
                if (!data)
                {
                    Log.warn([identifier, name]
                    {
                        return "Profile '" + identifier + "': no tilt file '" + name
                            + "' in data/ies, its light doesn't depend on its tilt";
                    });
                }
                return data;
            };
            if (const auto profile = PhotometricProfile::parse(*text, tiltFile))
            {
                loaded = std::make_shared<const PhotometricProfile>(*profile);
            }
        }
        profiles[identifier] = loaded;
        return loaded;
    }
}
