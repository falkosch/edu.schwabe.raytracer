#include "deformation_benchmarks.h"

#include "query_result.h"
#include "ray_set.h"
#include "timing.h"

#include <logging.h>

#include <raytracing/geometry/forms/meshes/Mesh.h>
#include <raytracing/geometry/partitioning/treebalancer/ObjectSAHKDTreeBalancer.h>
#include <raytracing/geometry/partitioning/treetraverser/WideKDTreeTraverser.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <intrin.h>
#include <memory>
#include <numbers>
#include <random>
#include <string>
#include <system_error>
#include <vector>

static const auto Log = logging::scope("Benchmark");

using namespace vectorization;
using namespace primitives;
using namespace raytracer;

namespace benchmarks
{
    namespace
    {
        // A motion goes from the mesh as loaded to its extreme and back in this many frames; the rays are traced after
        // each quarter, the last time in the mesh as loaded again.
        constexpr ASizeT Frames = 64;
        constexpr ASizeT FramesPerTrace = Frames / 4;

        const auto TwoPi = Two<Float>() * Pi<Float>();

        enum class Motion
        {
            // waves along x, displaced in y
            Wave,
            // turns about the y axis, more the higher
            Twist,
            // rolls the x axis up in the xy plane
            Bend,
            // each vertex on its own
            Noise
        };

        struct Scenario
        {
            const char* name;
            Motion motion;
            // the extreme: the waves' amplitude in sizes of the mesh, the turns over its height or width, the noise in
            // sizes of the mesh
            Float amount;
        };

        [[nodiscard]] std::string text(const char* const format, const auto... values)
        {
            std::array<char, 512> buffer{};
            std::snprintf(buffer.data(), buffer.size(), format, values...);
            return buffer.data();
        }

        template <typename T>
        [[nodiscard]] T median(std::vector<T> values) noexcept
        {
            std::ranges::sort(values);
            return values[values.size() / 2];
        }

        // Where the rest pose's vertices are at the given part of the scenario's amount
        [[nodiscard]] std::vector<Float4> pose(
            const Scenario& scenario, const Float part, const std::vector<Float4>& rest,
            const AxisAlignedBoundingBox& bounding, const std::vector<Float4>& noise
        )
        {
            const auto middle = center(bounding);
            const auto size = extents(bounding);
            const auto longest = max3(size);
            const auto amount = part * scenario.amount;
            const auto turns = TwoPi * amount;

            auto positions = rest;
            if (amount == Zero<Float>())
            {
                return positions;
            }
            for (auto i = Zero<ASizeT>(); i < rest.size(); ++i)
            {
                const auto p = rest[i] - middle;
                Float4 sines, cosines;
                switch (scenario.motion)
                {
                case Motion::Wave:
                    sines = sin(xxxx(p) * Float4(static_cast<Float>(12) / longest));
                    positions[i] =
                        rest[i] + sines * Float4(Zero<Float>(), amount * longest, Zero<Float>(), Zero<Float>());
                    break;
                case Motion::Twist:
                    sincos(yyyy(p) * Float4(turns / y(size)), sines, cosines);
                    positions[i] = middle
                        + p * (cosines * (OneX<Float4>() + OneZ<Float4>()) + (OneY<Float4>() + OneW<Float4>()))
                        + swizzle<2, 1, 0, 3>(p) * sines * (OneX<Float4>() - OneZ<Float4>());
                    break;
                case Motion::Bend:
                    {
                        const auto radius = x(size) / turns;
                        sincos(xxxx(p) * Float4(One<Float>() / radius), sines, cosines);
                        const auto direction = sines * OneX<Float4>() + cosines * OneY<Float4>();
                        positions[i] = middle + (yyyy(p) + Float4(radius)) * direction
                            + p * OneZ<Float4>() - Float4(Zero<Float>(), radius, Zero<Float>(), Zero<Float>());
                        break;
                    }
                case Motion::Noise:
                    positions[i] = rest[i] + noise[i] * Float4(amount * longest);
                    break;
                }
            }
            return positions;
        }

        [[nodiscard]] std::unique_ptr<Mesh> load(const std::string& meshFile)
        {
            return Mesh::loadFromOffFile(
                meshFile, false, std::make_unique<WideKDTreeTraverser<FacetIntersection>>(),
                std::make_unique<ObjectSAHKDTreeBalancer>()
            );
        }

        // The rays that hit in one mesh only, or at another distance than by rounding
        [[nodiscard]] ASizeT
        countOtherHits(const Mesh& meshA, const Mesh& meshB, const std::vector<RayCast>& rayCasts) noexcept
        {
            auto count = Zero<ASizeT>();
            for (const auto& rayCast : rayCasts)
            {
                FacetIntersection intersectionA, intersectionB;
                const auto distanceA = meshA.findNearestIntersection(rayCast, nullptr, intersectionA);
                const auto distanceB = meshB.findNearestIntersection(rayCast, nullptr, intersectionB);
                const auto other = distanceA < rayCast.maxDistance != distanceB < rayCast.maxDistance
                    || std::abs(distanceA - distanceB) > static_cast<Float>(1e-5) * rayCast.maxDistance;
                count += static_cast<ASizeT>(other);
            }
            return count;
        }

        void runScenario(const std::string& meshFile, const Scenario& scenario, const ASizeT repetitions)
        {
            // the mesh that deforms, and one that gets the same vertices and a new tree for each trace
            const auto mesh = load(meshFile);
            const auto fresh = load(meshFile);
            if (!mesh || !fresh || !mesh->getGraph())
            {
                Log.error([meshFile] { return "Failed to load " + meshFile + " with a KD-tree"; });
                return;
            }
            const auto rest = mesh->getVertices();
            const auto bounding = mesh->getBounding();

            auto generator = std::mt19937{42};
            auto uniform = std::uniform_real_distribution<float>{-1.f, 1.f};
            std::vector<Float4> noise;
            for (auto i = Zero<ASizeT>(); i < rest.size(); ++i)
            {
                const auto x = static_cast<Float>(uniform(generator));
                const auto y = static_cast<Float>(uniform(generator));
                const auto z = static_cast<Float>(uniform(generator));
                noise.emplace_back(x, y, z, Zero<Float>());
            }

            const WideKDTreeTraverser<FacetIntersection> traverser;
            std::vector<std::uint64_t> deformations, builds;
            auto rebuilds = Zero<ASizeT>(), otherHits = Zero<ASizeT>();
            for (auto frame = One<ASizeT>(); frame <= Frames; ++frame)
            {
                const auto phase = TwoPi * static_cast<Float>(frame) / static_cast<Float>(Frames);
                const auto part = frame < Frames ? Half<Float>() * (One<Float>() - std::cos(phase)) : Zero<Float>();
                const auto positions = pose(scenario, part, rest, bounding, noise);

                const auto start = __rdtsc();
                const auto refitted = mesh->deform(positions);
                deformations.push_back(__rdtsc() - start);
                rebuilds += static_cast<ASizeT>(!refitted);

                if (frame % FramesPerTrace == 0)
                {
                    fresh->deform(positions);
                    const auto startBuild = __rdtsc();
                    fresh->setTreeBalancer(std::make_unique<ObjectSAHKDTreeBalancer>());
                    builds.push_back(__rdtsc() - startBuild);

                    const auto rays = createIncoherentRays(mesh->getBounding()).rayCasts;
                    otherHits += countOtherHits(*mesh, *fresh, rays);
                    const auto rayCount = static_cast<double>(rays.size());
                    const auto nodes = [&](const Mesh& m)
                    {
                        const auto result = countQuery(Query::Nearest, m, traverser, rays);
                        return static_cast<double>(result.kdTreeNodesVisited) / rayCount;
                    };
                    const auto cycles = [&](const Mesh& m)
                    {
                        return timeQuery(Query::Nearest, m, rays, repetitions).bestCoreCycles;
                    };
                    const auto deformedCycles = cycles(*mesh), freshCycles = cycles(*fresh);
                    const auto deformedNodes = nodes(*mesh), freshNodes = nodes(*fresh);
                    Log.info([=]
                    {
                        return text(
                            "  %s at %3.0f %%: %.0f cycles/ray, %.2f nodes/ray; with a new tree: %.0f cycles/ray, "
                            "%.2f nodes/ray", scenario.name, 100.0 * static_cast<double>(part), deformedCycles,
                            deformedNodes, freshCycles, freshNodes
                        );
                    });
                }
            }

            const auto total = [](const std::vector<std::uint64_t>& values)
            {
                auto sum = 0.0;
                for (const auto value : values)
                {
                    sum += static_cast<double>(value) * 1e-6;
                }
                return sum;
            };
            Log.info([=, m = median(deformations), mean = total(deformations) / static_cast<double>(Frames),
                         longest = std::ranges::max(deformations), b = median(builds)]
            {
                return text(
                    "%s: %s: %.2f M cycles per frame (median of %zu, mean %.2f, at most %.2f), %zu new trees; a new "
                    "tree alone: %.2f M cycles", meshFile.c_str(), scenario.name, static_cast<double>(m) * 1e-6, Frames,
                    mean, static_cast<double>(longest) * 1e-6, rebuilds, static_cast<double>(b) * 1e-6
                );
            });
            if (otherHits > Zero<ASizeT>())
            {
                Log.warn([=] { return text("  %zu rays hit something else than with a new tree", otherHits); });
            }
        }
    }

    void runDeformationBenchmarks(const std::vector<std::string>& meshFiles, const ASizeT repetitions)
    {
        for (const auto& meshFile : meshFiles)
        {
            auto error = std::error_code();
            if (!std::filesystem::exists(meshFile, error))
            {
                Log.warn([meshFile]
                {
                    return "Skipping " + meshFile + ": file not found (run from data/ or pass --data=<dir>)";
                });
                continue;
            }
            for (const auto& scenario : {
                     Scenario{"wave", Motion::Wave, static_cast<Float>(0.1)},
                     Scenario{"twist", Motion::Twist, Half<Float>()}, Scenario{"bend", Motion::Bend, Half<Float>()},
                     Scenario{"noise", Motion::Noise, static_cast<Float>(0.01)}
                 })
            {
                runScenario(meshFile, scenario, repetitions);
            }
        }
    }
}
