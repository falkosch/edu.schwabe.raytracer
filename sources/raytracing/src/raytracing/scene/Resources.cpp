#include "raytracing/scene/Resources.h"
#include "../../stdafx.h"

#include "raytracing/common/HDRImage.h"
#include "raytracing/geometry/partitioning/treebalancer/ArithmeticMeanKDTreeBalancer.h"
#include "raytracing/geometry/partitioning/treebalancer/BruteForceSAHKDTreeBalancer.h"
#include "raytracing/geometry/partitioning/treebalancer/FixedIterationsSAHKDTreeBalancer.h"
#include "raytracing/geometry/partitioning/treebalancer/MaxAxisKDTreeBalancer.h"
#include "raytracing/geometry/partitioning/treebalancer/MedianKDTreeBalancer.h"
#include "raytracing/geometry/partitioning/treebalancer/RotatingAxisKDTreeBalancer.h"
#include "raytracing/geometry/partitioning/treetraverser/NaiveKDTreeTraverser.h"
#include "raytracing/geometry/partitioning/treetraverser/WideKDTreeTraverser.h"
#include "raytracing/geometry/partitioning/treetraverser/VoxelizationKDTreeTraverser.h"

#include <algorithm>
#include <fstream>
#include <iterator>
#include <ranges>
#include <string>

namespace raytracer
{
    Resources::Resources()
        : meshes(), textures(), meshTreeBalancer([]
        {
            // return std::make_unique<RotatingAxisKDTreeBalancer>();
            // return std::make_unique<MaxAxisKDTreeBalancer>();
            // return std::make_unique<MedianKDTreeBalancer>();
            // return std::make_unique<ArithmeticMeanKDTreeBalancer>();
            // return std::make_unique<FixedIterationsSAHKDTreeBalancer>(5);
            return std::make_unique<BruteForceSAHKDTreeBalancer>();
        }), revertedNormalsCheckList()
    {
        meshes["triangle"] = Mesh::buildTriangleMesh();
        meshes["plane"] = Mesh::buildPlaneMesh();
        meshes["cube"] = Mesh::buildCubeMesh();

        // revertedNormalsCheckList.push_back("meshes/cone.off");
        std::sort(revertedNormalsCheckList.begin(), revertedNormalsCheckList.end());
    }

    Resources::~Resources() = default;

    bool Resources::hasRevertedNormals(const std::string& identifier) const
    {
        return std::binary_search(revertedNormalsCheckList.cbegin(), revertedNormalsCheckList.cend(), identifier);
    }

    Mesh* Resources::getMesh(const std::string& identifier)
    {
        auto found = meshes.find(identifier);
        if (found == meshes.end())
        {
            const std::string file = "meshes/" + identifier + ".off";
            found = meshes.find(file);

            if (found == meshes.end())
            {
                auto traverser = std::make_unique<WideKDTreeTraverser<FacetIntersection>>();
                // auto traverser = std::make_unique<NaiveKDTreeTraverser<FacetIntersection>>();
                // auto traverser = std::make_unique<VoxelizationKDTreeTraverser<FacetIntersection>>();

                auto newMesh = Mesh::loadFromOffFile(file, hasRevertedNormals(file), std::move(traverser),
                                                     meshTreeBalancer());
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

    HDRImage* Resources::loadPPM(const std::string& file, const std::string& cacheKey, const bool srgbColorConversion)
    {
        auto found = textures.find(cacheKey);
        if (found == textures.end())
        {
            found = textures.find(file);

            if (found == textures.end())
            {
                const auto loadedBitmap = Bitmap::loadPPM(file);
                if (!loadedBitmap)
                {
                    // a texture named in a scene file that doesn't exist: the caller decides
                    return nullptr;
                }

                auto image = std::make_unique<HDRImage>(*loadedBitmap, srgbColorConversion);
                auto* ptr = image.get();
                textures[file != cacheKey ? cacheKey : file] = std::move(image);
                return ptr;
            }
        }
        return found->second.get();
    }

    HDRImage* Resources::getPPM(const std::string& identifier)
    {
        return loadPPM("textures/" + identifier + ".ppm", identifier, true);
    }

    HDRImage* Resources::getLinearPPM(const std::string& identifier)
    {
        return loadPPM("textures/" + identifier + ".ppm", "linear:" + identifier, false);
    }

    HDRImage* Resources::getGobo(const std::string& identifier)
    {
        return loadPPM("gobos/" + identifier + ".ppm", "gobo:" + identifier, true);
    }

    std::shared_ptr<const PhotometricProfile> Resources::getProfile(const std::string& identifier)
    {
        if (const auto found = profiles.find(identifier); found != profiles.end())
        {
            return found->second;
        }
        std::ifstream file("ies/" + identifier + ".ies", std::ios::binary);
        std::shared_ptr<const PhotometricProfile> loaded;
        if (file)
        {
            const std::string text{std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
            if (auto profile = PhotometricProfile::parse(text))
            {
                loaded = std::make_shared<const PhotometricProfile>(std::move(*profile));
            }
        }
        profiles[identifier] = loaded;
        return loaded;
    }
}
