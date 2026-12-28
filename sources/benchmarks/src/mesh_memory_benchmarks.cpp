#include "mesh_memory_benchmarks.h"

#include "allocation_counter.h"

#include <logging.h>

#include <raytracing/geometry/forms/meshes/Mesh.h>
#include <raytracing/geometry/partitioning/treebalancer/BruteForceSAHKDTreeBalancer.h>
#include <raytracing/geometry/partitioning/treebalancer/ObjectSAHKDTreeBalancer.h>
#include <raytracing/geometry/partitioning/treetraverser/WideKDTreeTraverser.h>

#include <array>
#include <cstdio>
#include <filesystem>
#include <memory>
#include <string>
#include <system_error>

static const auto Log = logging::scope("Benchmark");

using namespace vectorization;
using namespace raytracer;

namespace benchmarks
{
    namespace
    {
        [[nodiscard]] std::string perFacet(const double bytes, const ASizeT facets)
        {
            std::array<char, 64> buffer{};
            std::snprintf(buffer.data(), buffer.size(), "%.1f", bytes / static_cast<double>(facets));
            return buffer.data();
        }

        void logMeshMemory(const std::string& meshFile, const char* const balancerName,
                           std::unique_ptr<const KDTreeBalancer> balancer)
        {
            startCountingAllocations();
            auto traverser = std::make_unique<WideKDTreeTraverser<FacetIntersection>>();
            const auto mesh =
                meshFile.ends_with(".obj") ? Mesh::loadFromObjFile(meshFile, std::move(traverser), std::move(balancer))
                : meshFile.ends_with(".gltf") || meshFile.ends_with(".glb")
                    ? Mesh::loadFromGltfFile(meshFile, meshFile, std::move(traverser), std::move(balancer))
                    : Mesh::loadFromOffFile(meshFile, false, std::move(traverser), std::move(balancer));
            const auto allocated = allocatedBytes();
            stopCountingAllocations();
            const auto facets = mesh->getFaceCount();
            if (facets == 0)
            {
                Log.error([meshFile] { return "Failed to load " + meshFile; });
                return;
            }
            const auto memory = mesh->getMemory();
            const auto entries = mesh->getGraph() ? mesh->getGraph()->leafGeometry.size() : Zero<ASizeT>();
            Log.info([=, name = std::string(balancerName), megabytes = static_cast<double>(allocated) / 1048576.0]
            {
                const auto of = [facets](const ASizeT bytes) { return perFacet(static_cast<double>(bytes), facets); };
                return meshFile + " (" + name + "): " + std::to_string(facets) + " facets, "
                    + perFacet(static_cast<double>(entries), facets) + " leaf entries per facet, "
                    + perFacet(megabytes, 1) + " MB allocated; bytes per facet: allocated "
                    + perFacet(static_cast<double>(allocated), facets) + ", members " + of(memory.total())
                    + " (vertices " + of(memory.vertices) + ", facets " + of(memory.facets) + ", hits "
                    + of(memory.hits) + ", planes " + of(memory.planes) + ", leaves " + of(memory.leaves)
                    + ", nodes " + of(memory.nodes) + ", tree " + of(memory.tree) + ", deformation "
                    + of(memory.deformation) + ")";
            });
        }
    }

    void runMeshMemoryBenchmarks(const std::vector<std::string>& meshFiles)
    {
        Log.info([] { return "Mesh memory: bytes per facet, with the object SAH and with planes (brute force SAH)"; });
        for (const auto& meshFile : meshFiles)
        {
            if (auto error = std::error_code(); !std::filesystem::exists(meshFile, error))
            {
                Log.warn([meshFile]
                {
                    return "Skipping " + meshFile + ": file not found (run from data/ or pass --data=<dir>)";
                });
                continue;
            }
            logMeshMemory(meshFile, "object SAH", std::make_unique<ObjectSAHKDTreeBalancer>());
            logMeshMemory(meshFile, "planes", std::make_unique<BruteForceSAHKDTreeBalancer>());
        }
    }
}
