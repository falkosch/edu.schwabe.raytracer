#include "scene_benchmarks.h"
#include "time_stamp.h"

#include "ray_set.h"

#include <logging.h>

#include <raytracing/common/StatisticsCookie.h>
#include <raytracing/geometry/forms/Box.h>
#include <raytracing/geometry/forms/Sphere.h>
#include <raytracing/geometry/partitioning/treebalancer/ObjectSAHKDTreeBalancer.h>
#include <raytracing/geometry/partitioning/treetraverser/WideKDTreeTraverser.h>
#include <raytracing/scene/Scene.h>

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdio>
#include <intrin.h>
#include <limits>
#include <memory>
#include <numeric>
#include <random>
#include <string>
#include <vector>

static const auto Log = logging::scope("Benchmark");

using namespace vectorization;
using namespace primitives;
using namespace raytracer;

namespace benchmarks
{
    namespace
    {
        constexpr int ObjectsPerAxis = 20;

        // how often the objects of a scenario move
        constexpr ASizeT Frames = 100;

        // keeps the timed passes from being optimized away
        volatile Float sink{};

        enum class Motion
        {
            // every moved object keeps its velocity, a tenth of the grid's spacing per frame
            Drift,
            // every moved object jumps anywhere into the grid
            Jump
        };

        struct Scenario
        {
            const char* name;
            ASizeT movedObjects;
            Motion motion;
        };

        struct RayCosts
        {
            double cycles{}, nodesVisited{};
            ASizeT hits{};
            double distanceSum{};
        };

        [[nodiscard]] std::string text(const char* const format, const auto... values)
        {
            std::array<char, 512> buffer{};
            std::snprintf(buffer.data(), buffer.size(), format, values...);
            return buffer.data();
        }

        void addObjects(Scene& scene)
        {
            for (auto i = Zero<int>(); i < ObjectsPerAxis * ObjectsPerAxis * ObjectsPerAxis; ++i)
            {
                const auto layer = i / (ObjectsPerAxis * ObjectsPerAxis);
                const Float3 position(
                    static_cast<Float>(i % ObjectsPerAxis),
                    static_cast<Float>(i / ObjectsPerAxis % ObjectsPerAxis),
                    static_cast<Float>(layer)
                );
                auto object = std::make_unique<SceneObject>("object " + std::to_string(i));
                if (i % 2 == 0)
                {
                    object->setForm(std::make_unique<Sphere>());
                }
                else
                {
                    object->setForm(std::make_unique<Box>());
                }
                object->scale(Float3(static_cast<Float>(0.25)));
                object->rotate(position * Float3(static_cast<Float>(30)));
                object->translate(position);
                scene.getSceneObjects().push_back(std::move(object));
            }
        }

        [[nodiscard]] std::uint64_t median(std::vector<std::uint64_t> values) noexcept
        {
            std::ranges::sort(values);
            return values[values.size() / 2];
        }

        [[nodiscard]] RayCosts
        traceRays(const Scene& scene, const std::vector<RayCast>& rayCasts, const ASizeT repetitions) noexcept
        {
            auto costs = RayCosts();
            auto statistics = StatisticsCookie();
            StatisticsCookie::current = &statistics;
            for (const auto& rayCast : rayCasts)
            {
                auto intersection = SceneIntersection();
                if (const auto distance = scene.findNearestIntersection(rayCast, nullptr, intersection);
                    distance < rayCast.maxDistance)
                {
                    ++costs.hits;
                    costs.distanceSum += static_cast<double>(distance);
                }
            }
            StatisticsCookie::current = nullptr;

            auto best = std::numeric_limits<std::uint64_t>::max();
            for (auto repetition = Zero<ASizeT>(); repetition < repetitions; ++repetition)
            {
                auto distanceSum = Zero<Float>();
                const auto start = timeStamp();
                for (const auto& rayCast : rayCasts)
                {
                    auto intersection = SceneIntersection();
                    distanceSum += scene.findNearestIntersection(rayCast, nullptr, intersection);
                }
                best = std::min(best, timeStamp() - start);
                sink = sink + distanceSum;
            }
            const auto rayCount = static_cast<double>(rayCasts.size());
            costs.cycles = static_cast<double>(best) / rayCount;
            costs.nodesVisited = static_cast<double>(statistics.kdTreeNodesVisited) / rayCount;
            return costs;
        }

        void runScenario(const Scenario& scenario, const ASizeT repetitions)
        {
            Scene scene{
                std::make_unique<WideKDTreeTraverser<SceneIntersection>>(),
                std::make_unique<ObjectSAHKDTreeBalancer>()
            };
            addObjects(scene);
            scene.buildSceneGraph();
            const auto space = scene.getSceneGraph()->rootBounding;
            const auto rayCasts = createIncoherentRays(space).rayCasts;

            auto generator = std::mt19937{42};
            auto uniform = std::uniform_real_distribution{-1.f, 1.f};
            const auto random = [&]
            {
                const auto x = static_cast<Float>(uniform(generator));
                const auto y = static_cast<Float>(uniform(generator));
                const auto z = static_cast<Float>(uniform(generator));
                return Float3(x, y, z);
            };

            std::vector<SceneObject*> moved;
            for (const auto& object : scene.getSceneObjects())
            {
                moved.push_back(object.get());
            }
            std::ranges::shuffle(moved, generator);
            moved.resize(scenario.movedObjects);
            std::vector<Float3> velocities;
            for (auto i = Zero<ASizeT>(); i < moved.size(); ++i)
            {
                velocities.push_back(random() * Float3(static_cast<Float>(0.1)));
            }

            std::vector<std::uint64_t> updates;
            for (auto frame = Zero<ASizeT>(); frame < Frames; ++frame)
            {
                for (auto i = Zero<ASizeT>(); i < moved.size(); ++i)
                {
                    if (scenario.motion == Motion::Jump)
                    {
                        // between two random places of the grid
                        const auto target = random() * Float3(Half<Float>() * static_cast<Float>(ObjectsPerAxis));
                        moved[i]->translate(target - velocities[i]);
                        velocities[i] = target;
                    }
                    else
                    {
                        moved[i]->translate(velocities[i]);
                    }
                }
                const auto start = timeStamp();
                scene.updateSceneGraph(moved);
                updates.push_back(timeStamp() - start);
            }
            const auto [updatedCycles, updatedNodesVisited, updatedHits, updatedDistanceSum] =
                traceRays(scene, rayCasts, repetitions);

            std::vector<std::uint64_t> builds;
            for (auto build = Zero<ASizeT>(); build < repetitions; ++build)
            {
                const auto start = timeStamp();
                scene.buildSceneGraph();
                builds.push_back(timeStamp() - start);
            }
            const auto [builtCycles, builtNodesVisited, builtHits, builtDistanceSum] =
                traceRays(scene, rayCasts, repetitions);

            Log.info([=, u = median(updates), longest = std::ranges::max(updates), b = median(builds)]
            {
                return text(
                    "%s: update %.3f M cycles (median of %zu, at most %.3f), build %.3f M cycles, %.1f times as long",
                    scenario.name, static_cast<double>(u) * 1e-6, Frames, static_cast<double>(longest) * 1e-6,
                    static_cast<double>(b) * 1e-6, static_cast<double>(b) / static_cast<double>(u)
                );
            });
            Log.info([=]
            {
                return text(
                    "  after %zu updates: %.0f cycles/ray, %.2f nodes/ray; built anew: %.0f cycles/ray, %.2f nodes/ray",
                    Frames, updatedCycles, updatedNodesVisited, builtCycles, builtNodesVisited
                );
            });
            if (updatedHits != builtHits || updatedDistanceSum != builtDistanceSum)
            {
                Log.warn([=]
                {
                    return text(
                        "  other hits: %zu, distance sum %f; built anew: %zu, distance sum %f", updatedHits,
                        updatedDistanceSum, builtHits, builtDistanceSum
                    );
                });
            }
        }
    }

    void runSceneBenchmarks(const ASizeT repetitions)
    {
        constexpr auto Objects = static_cast<ASizeT>(ObjectsPerAxis) * ObjectsPerAxis * ObjectsPerAxis;
        for (const auto& scenario : {
                 Scenario{"1 object drifts", One<ASizeT>(), Motion::Drift},
                 Scenario{"1 object jumps", One<ASizeT>(), Motion::Jump},
                 Scenario{"1 % drift", Objects / 100, Motion::Drift},
                 Scenario{"1 % jump", Objects / 100, Motion::Jump},
                 Scenario{"10 % drift", Objects / 10, Motion::Drift},
                 Scenario{"10 % jump", Objects / 10, Motion::Jump},
                 Scenario{"25 % drift", Objects / 4, Motion::Drift},
                 Scenario{"25 % jump", Objects / 4, Motion::Jump},
                 Scenario{"all drift", Objects, Motion::Drift},
                 Scenario{"all jump", Objects, Motion::Jump}
             })
        {
            runScenario(scenario, repetitions);
        }
    }
}
