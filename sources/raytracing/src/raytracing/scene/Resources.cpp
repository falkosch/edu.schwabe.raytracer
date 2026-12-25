#include "raytracing/scene/Resources.h"
#include "../../stdafx.h"

#include "raytracing/common/HDRImage.h"
#include "raytracing/common/clamp_texels.h"
#include "raytracing/common/load_coded_image.h"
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

        // An image of data/textures as a mesh's file names it (the file's name without its folders), with its alpha:
        // 4 bytes per texel, the rows from the bottom. A PNG or JPEG file; false, with an error in the log, where it
        // doesn't load.
        struct MeshImage
        {
            ASizeT width{};
            ASizeT height{};
            std::vector<unsigned char> bgra;

            [[nodiscard]] bool load(const std::string& written, const std::string& mesh)
            {
                const auto name = written.substr(written.find_last_of("/\\") + 1);
                const auto extension = extensionOf(name);
                const auto png = extension == ".png";
                auto w = 0;
                auto h = 0;
                if ((!png && extension != ".jpg" && extension != ".jpeg")
                    || !loadCodedImage("textures/" + name, png ? "PNG" : "JPEG", w, h, bgra, true) || w <= 0 || h <= 0)
                {
                    Log.error([name, mesh]
                    {
                        return mesh + ": its image '" + name + "' doesn't load from data/textures (a PNG or JPEG file)";
                    });
                    return false;
                }
                width = static_cast<ASizeT>(w);
                height = static_cast<ASizeT>(h);
                return true;
            }
        };

        // The cutouts and normal maps of an OBJ mesh's materials, as its library names them: the mesh's own, as its
        // shape is
        void loadMeshMaps(Mesh& mesh, const std::string& file)
        {
            const auto& materials = mesh.getMaterials();
            for (auto index = Zero<ASizeT>(); index < materials.size(); ++index)
            {
                const auto& material = materials[index];
                if (MeshImage image; !material.opacityTexture.empty() && image.load(material.opacityTexture, file))
                {
                    auto mask = std::make_shared<const CutoutMask>(
                        CutoutMask::ofImage(image.width, image.height, image.bgra, material.opacityChannel)
                    );
                    // an image that is opaque everywhere takes no test
                    if (mask->cutsAnything())
                    {
                        mesh.setCutout(index + One<ASizeT>(), std::move(mask));
                        Log.info([file, name = material.name, image = material.opacityTexture]
                        {
                            return file + ": its material " + name + " cut out by " + image;
                        });
                    }
                }
                if (MeshImage image; !material.normalTexture.empty()
                    && material.normalStrength != Zero<Float>() && image.load(material.normalTexture, file))
                {
                    mesh.setNormalMap(
                        index + One<ASizeT>(),
                        std::make_shared<const NormalMap>(
                            image.width, image.height, std::move(image.bgra), material.normalStrength
                        )
                    );
                    Log.info([file, name = material.name, image = material.normalTexture]
                    {
                        return file + ": its material " + name + " with the normals of " + image;
                    });
                }
            }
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
        meshes["triangle"] = {Mesh::buildTriangleMesh(), scene, true};
        meshes["plane"] = {Mesh::buildPlaneMesh(), scene, true};
        meshes["cube"] = {Mesh::buildCubeMesh(), scene, true};

        // revertedNormalsCheckList.push_back("meshes/cone.off");
        std::ranges::sort(revertedNormalsCheckList);
    }

    Resources::~Resources() = default;

    Resources::Counts Resources::counts() const noexcept
    {
        return {meshes.size(), textures.size(), profiles.size(), gobos.size()};
    }

    void Resources::beginScene() noexcept
    {
        sceneBegan = true;
    }

    bool Resources::retriesLoads() const noexcept
    {
        const auto failed = [](const auto& entry) { return entry.second.failed; };
        return sceneBegan
            && (std::ranges::any_of(meshes, failed) || std::ranges::any_of(textures, failed)
                || std::ranges::any_of(profiles, failed) || std::ranges::any_of(gobos, failed));
    }

    void Resources::startBuild()
    {
        if (!sceneBegan)
        {
            return;
        }
        sceneBegan = false;
        ++scene;
        const auto failed = [](const auto& entry) { return entry.second.failed; };
        std::erase_if(meshes, failed);
        std::erase_if(textures, failed);
        std::erase_if(profiles, failed);
        std::erase_if(gobos, failed);
    }

    void Resources::finishBuild()
    {
        // fetched by this scene or the one before it
        const auto unused = [this](const auto& entry)
        {
            return !entry.second.builtIn && entry.second.scene + One<UInt_32>() < scene;
        };
        const auto before = counts();
        std::erase_if(meshes, unused);
        std::erase_if(textures, unused);
        std::erase_if(profiles, unused);
        std::erase_if(gobos, unused);
        if (const auto after = counts(); after != before)
        {
            Log.info([before, after]
            {
                return "Released " + std::to_string(before.meshes - after.meshes) + " meshes, "
                    + std::to_string(before.textures - after.textures) + " textures, "
                    + std::to_string(before.profiles - after.profiles) + " profiles and "
                    + std::to_string(before.gobos - after.gobos) + " gobos that the last two scenes don't use";
            });
        }
    }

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
                if (obj)
                {
                    loadMeshMaps(*newMesh, file);
                }
                auto* ptr = newMesh.get();
                const auto failed = newMesh->getFaceCount() == Zero<ASizeT>();
                meshes[file] = {std::move(newMesh), scene, false, failed};
                return ptr;
            }
        }
        found->second.scene = scene;
        return found->second.value.get();
    }

    void Resources::setMeshTreeBalancer(std::function<std::unique_ptr<const KDTreeBalancer>()> balancerFactory)
    {
        meshTreeBalancer = std::move(balancerFactory);
        for (const auto& kept : meshes | std::views::values)
        {
            // a file that didn't load has no facets to build a tree over
            if (kept.value->getFaceCount() > Zero<ASizeT>())
            {
                kept.value->setTreeBalancer(meshTreeBalancer());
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
            found->second.scene = scene;
            return found->second.value.get();
        }
        const auto loadedBitmap = loader(file);
        if (!loadedBitmap)
        {
            // a texture named in a scene file that doesn't exist: the caller decides; not tried again in this scene
            textures[cacheKey] = {nullptr, scene, false, true};
            return nullptr;
        }

        auto image = std::make_unique<HDRImage>(*loadedBitmap, srgbColorConversion);
        image->buildMipLevels();
        auto* ptr = image.get();
        textures[cacheKey] = {std::move(image), scene};
        return ptr;
    }

    HDRImage* Resources::loadLinear(
        const std::string& file, std::unique_ptr<HDRImage> (*const loader)(const std::string&)
    )
    {
        if (const auto found = textures.find(file); found != textures.end())
        {
            found->second.scene = scene;
            return found->second.value.get();
        }
        auto image = loader(file);
        if (!image)
        {
            // a texture named in a scene file that doesn't exist: the caller decides; not tried again in this scene
            textures[file] = {nullptr, scene, false, true};
            return nullptr;
        }
        clampTexels(*image);
        image->buildMipLevels();
        auto* const loaded = image.get();
        textures[file] = {std::move(image), scene};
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
            found->second.scene = scene;
            return found->second.value;
        }
        const auto bitmap = Bitmap::loadPPM("gobos/" + identifier + ".ppm");
        if (!bitmap)
        {
            // named in a scene file but missing: tried again with the next scene
            gobos[identifier] = {nullptr, scene, false, true};
            return nullptr;
        }
        auto loaded = std::make_shared<const SpotGobo>(std::make_unique<const HDRImage>(*bitmap, true));
        gobos[identifier] = {loaded, scene};
        return loaded;
    }

    std::shared_ptr<const PhotometricProfile> Resources::getProfile(const std::string& identifier)
    {
        if (const auto found = profiles.find(identifier); found != profiles.end())
        {
            found->second.scene = scene;
            return found->second.value;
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
        profiles[identifier] = {loaded, scene, false, !loaded};
        return loaded;
    }
}
