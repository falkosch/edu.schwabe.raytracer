#include "csg_benchmarks.h"
#include "time_stamp.h"

#include "allocation_counter.h"

#include <logging.h>

#include <raytracing/geometry/forms/Box.h>
#include <raytracing/geometry/forms/Sphere.h>
#include <raytracing/geometry/forms/csg/CSGLayer.h>
#include <raytracing/geometry/forms/csg/CSGNode.h>

#include <array>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <intrin.h>
#include <memory>
#include <random>
#include <string>
#include <utility>
#include <vector>

static const auto Log = logging::scope("Benchmark");

using namespace vectorization;
using namespace primitives;
using namespace raytracer;

namespace benchmarks
{
    namespace
    {
        // the rays of a model, through its bounds from all around
        constexpr ASizeT RayCount = 4096;

        // the rays are timed for at least this long
        constexpr double MinimumSeconds = 0.2;

        // keeps the timed rays from being optimized away
        volatile Float sink{};

        enum class Model
        {
            SpheresOnTop,
            SpheresCutOut,
            OverlappingCutouts
        };

        // A solid of a model: the box or a sphere, placed
        struct Solid
        {
            bool box;
            TransformInfo transform;
            bool cutout;
        };

        struct Measurement
        {
            double cycles{}, buildMilliseconds{};
            std::int64_t bytes{};
            Float estimate{};
            std::vector<Float> distances;
        };

        [[nodiscard]] std::string text(const char* const format, const auto... values)
        {
            std::array<char, 512> buffer{};
            std::snprintf(buffer.data(), buffer.size(), format, values...);
            return buffer.data();
        }

        [[nodiscard]] const char* nameOf(const Model model) noexcept
        {
            switch (model)
            {
            case Model::SpheresOnTop: return "spheres on a plate";
            case Model::SpheresCutOut: return "spheres cut out of a plate";
            default: return "box minus overlapping spheres";
            }
        }

        // The plate from -1 to 1, 0.5 thick, with a grid of spheres on its top, half in it (n of about the count), or
        // the box from -1 to 1 without a 3D grid of spheres that overlap their neighbors along the axes
        [[nodiscard]] std::vector<Solid> solidsOf(const Model model, const ASizeT count)
        {
            std::vector<Solid> solids;
            Solid box{true, {}, false};
            if (model == Model::OverlappingCutouts)
            {
                solids.push_back(box);
                const auto perAxis = std::max(1, static_cast<int>(std::lround(std::cbrt(static_cast<double>(count)))));
                const auto spacing = Two<Float>() / static_cast<Float>(perAxis);
                for (auto i = 0; i < perAxis * perAxis * perAxis; ++i)
                {
                    const auto at = [&](const int index)
                    {
                        return multiplyAdd(static_cast<Float>(index) + Half<Float>(), spacing, NegativeOne<Float>());
                    };
                    Solid sphere{false, {}, true};
                    sphere.transform.translation =
                        Float3(at(i % perAxis), at(i / perAxis % perAxis), at(i / perAxis / perAxis));
                    sphere.transform.scale = Float3(static_cast<Float>(0.6) * spacing);
                    solids.push_back(sphere);
                }
                return solids;
            }
            const auto top = static_cast<Float>(0.25);
            box.transform.scale = Float3(One<Float>(), top, One<Float>());
            solids.push_back(box);
            const auto perAxis = std::max(1, static_cast<int>(std::lround(std::sqrt(static_cast<double>(count)))));
            const auto spacing = Two<Float>() / static_cast<Float>(perAxis);
            for (auto i = 0; i < perAxis * perAxis; ++i)
            {
                const auto at = [&](const int index)
                {
                    return multiplyAdd(static_cast<Float>(index) + Half<Float>(), spacing, NegativeOne<Float>());
                };
                Solid sphere{false, {}, model == Model::SpheresCutOut};
                sphere.transform.translation = Float3(at(i % perAxis), top, at(i / perAxis));
                sphere.transform.scale = Float3(static_cast<Float>(0.4) * spacing);
                solids.push_back(sphere);
            }
            return solids;
        }

        [[nodiscard]] std::unique_ptr<const Form> formOf(const Solid& solid)
        {
            return solid.box ? std::unique_ptr<const Form>(std::make_unique<Box>())
                             : std::unique_ptr<const Form>(std::make_unique<Sphere>());
        }

        // A balanced tree of unions over the solids from begin to end
        [[nodiscard]] CSGOperand unionOf(const std::vector<const Solid*>& solids, const ASizeT begin, const ASizeT end)
        {
            if (end - begin == 1)
            {
                return CSGOperand(formOf(*solids[begin]), solids[begin]->transform);
            }
            const auto middle = begin + (end - begin) / 2;
            return CSGOperand(std::make_unique<CSGNode>(
                CSGOperation::Union, unionOf(solids, begin, middle), unionOf(solids, middle, end)
            ));
        }

        [[nodiscard]] std::unique_ptr<const Form> nodesOf(const std::vector<Solid>& solids)
        {
            std::vector<const Solid*> positives, cutouts;
            for (const auto& solid : solids)
            {
                (solid.cutout ? cutouts : positives).push_back(&solid);
            }
            if (cutouts.empty())
            {
                const auto middle = positives.size() / 2;
                return std::make_unique<CSGNode>(
                    CSGOperation::Union, unionOf(positives, 0, middle), unionOf(positives, middle, positives.size())
                );
            }
            return std::make_unique<CSGNode>(
                CSGOperation::Difference, unionOf(positives, 0, positives.size()), unionOf(cutouts, 0, cutouts.size())
            );
        }

        // The layer of the solids; turned by a full turn, each operand keeps its matrices
        [[nodiscard]] std::unique_ptr<const Form> layerOf(const std::vector<Solid>& solids, const bool withMatrices)
        {
            std::vector<CSGLayerOperand> operands;
            operands.reserve(solids.size());
            for (const auto& solid : solids)
            {
                auto transform = solid.transform;
                if (withMatrices)
                {
                    transform.rotation = Float3(Zero<Float>(), static_cast<Float>(360), Zero<Float>());
                }
                operands.emplace_back(formOf(solid), transform, solid.cutout);
            }
            return std::make_unique<CSGLayer>(std::move(operands));
        }

        // Rays from a sphere around the bounds to points in them, back faces culled
        [[nodiscard]] std::vector<RayCast> raysThrough(const AxisAlignedBoundingBox& bounding)
        {
            std::mt19937 random(11);
            std::uniform_real_distribution<double> unit(0.0, 1.0);
            const auto middle = Half<Float4>() * (bounding.minimum + bounding.maximum);
            std::vector<RayCast> rays;
            rays.reserve(RayCount);
            for (auto i = Zero<ASizeT>(); i < RayCount; ++i)
            {
                const auto z = static_cast<Float>(2.0 * unit(random) - 1.0);
                const auto azimuth = static_cast<Float>(2.0 * 3.141592653589793 * unit(random));
                const auto across = std::sqrt(One<Float>() - z * z);
                const auto origin = middle
                    + Float4(static_cast<Float>(4))
                        * Float4(across * std::cos(azimuth), across * std::sin(azimuth), z, Zero<Float>());
                // drawn one after the other: the order of a call's arguments is the compiler's
                const auto fx = static_cast<Float>(unit(random));
                const auto fy = static_cast<Float>(unit(random));
                const auto fz = static_cast<Float>(unit(random));
                const auto fractions = Float4(fx, fy, fz, Zero<Float>());
                const auto target = oneW(multiplyAdd(bounding.maximum - bounding.minimum, fractions, bounding.minimum));
                rays.emplace_back(
                    Ray(origin, normalize3(zeroW(target - origin))), cullingOrientationToMask(-1), Zero<Size2>(),
                    static_cast<Float>(1000)
                );
            }
            return rays;
        }

        // Builds the form (its memory counted), and times its nearest hits with their records over the rays
        template <typename Build>
        [[nodiscard]] Measurement measure(const Build& build, const std::vector<RayCast>* rays)
        {
            Measurement measurement;
            startCountingAllocations();
            const auto buildStart = std::chrono::steady_clock::now();
            const auto form = build();
            measurement.buildMilliseconds =
                std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - buildStart).count();
            measurement.bytes = allocatedBytes();
            stopCountingAllocations();
            measurement.estimate = form->getIndividualIntersectionCosts();
            const auto own = rays ? std::vector<RayCast>() : raysThrough(form->getBounding());
            const auto& casts = rays ? *rays : own;
            FacetIntersection hit{};
            measurement.distances.resize(casts.size());
            for (auto i = Zero<ASizeT>(); i < casts.size(); ++i)
            {
                measurement.distances[i] = form->findNearestIntersection(casts[i], nullptr, hit);
            }
            auto passes = Zero<ASizeT>();
            auto cycles = std::uint64_t{0};
            const auto start = std::chrono::steady_clock::now();
            do
            {
                auto sum = Zero<Float>();
                const auto passStart = timeStamp();
                for (const auto& cast : casts)
                {
                    sum += form->findNearestIntersection(cast, nullptr, hit);
                }
                cycles += timeStamp() - passStart;
                sink = sum;
                ++passes;
            } while (std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count() < MinimumSeconds);
            measurement.cycles = static_cast<double>(cycles) / static_cast<double>(passes * casts.size());
            return measurement;
        }

        // The rays whose nearest hits differ by more than rounding, and the first of them as text. Within a fifth of
        // the smallest spheres' radius (0.0044 at the most operands the nodes take), so that a missed sphere shows
        [[nodiscard]] std::pair<ASizeT, std::string> differences(
            const std::vector<Float>& distances, const std::vector<Float>& expected, const std::vector<RayCast>& rays
        )
        {
            auto count = Zero<ASizeT>();
            std::string first;
            for (auto i = Zero<ASizeT>(); i < distances.size(); ++i)
            {
                const auto near = std::isinf(expected[i])
                    ? std::isinf(distances[i])
                    : std::abs(distances[i] - expected[i]) <= static_cast<Float>(2e-4) * (One<Float>() + expected[i]);
                if (!near && count++ == 0)
                {
                    const auto& origin = rays[i].ray.origin;
                    const auto& direction = rays[i].ray.direction;
                    first = text(
                        "ray %zu from (%.9g, %.9g, %.9g) along (%.9g, %.9g, %.9g): %.9g instead of %.9g",
                        static_cast<size_t>(i), static_cast<double>(x(origin)), static_cast<double>(y(origin)),
                        static_cast<double>(z(origin)), static_cast<double>(x(direction)),
                        static_cast<double>(y(direction)), static_cast<double>(z(direction)),
                        static_cast<double>(distances[i]), static_cast<double>(expected[i])
                    );
                }
            }
            return {count, first};
        }

        [[nodiscard]] std::string summary(const char* const name, const Measurement& measurement, const ASizeT operands)
        {
            return text(
                "%s %.0f cycles/ray (estimated %.0f), built in %.2f ms, %.0f bytes/operand", name, measurement.cycles,
                static_cast<double>(measurement.estimate), measurement.buildMilliseconds,
                static_cast<double>(measurement.bytes) / static_cast<double>(operands)
            );
        }
    }

    void runCSGBenchmarks()
    {
        // built for the threads that build a tree together to start before the first measurement
        (void)layerOf(solidsOf(Model::OverlappingCutouts, 4096), false);
        constexpr ASizeT MaxNodeOperands = ASizeT{1} << (CSGNode::MaxDepth - 1);
        for (const auto model : {Model::SpheresOnTop, Model::SpheresCutOut, Model::OverlappingCutouts})
        {
            for (const auto count : {ASizeT{10}, ASizeT{100}, ASizeT{1000}, ASizeT{10000}, ASizeT{100000}})
            {
                const auto solids = solidsOf(model, count);
                const auto layer = measure([&] { return layerOf(solids, false); }, nullptr);
                const auto rays = raysThrough(layerOf(solids, false)->getBounding());
                const auto matrices = measure([&] { return layerOf(solids, true); }, &rays);
                auto line = text("%s, %zu operands:", nameOf(model), static_cast<size_t>(solids.size()));
                line += "\n    " + summary("layer", layer, solids.size());
                line += "\n    " + summary("layer, operands with matrices", matrices, solids.size());
                const auto [matricesApart, firstApart] = differences(matrices.distances, layer.distances, rays);
                if (solids.size() <= MaxNodeOperands)
                {
                    const auto nodes = measure([&] { return nodesOf(solids); }, &rays);
                    line += "\n    " + summary("CSG nodes", nodes, solids.size());
                    if (const auto [apart, first] = differences(layer.distances, nodes.distances, rays); apart > 0)
                    {
                        Log.warn([line, apart, first]
                        {
                            return line + text("\n    %zu rays hit the layer elsewhere than the nodes, ",
                                               static_cast<size_t>(apart)) + first;
                        });
                        continue;
                    }
                }
                else
                {
                    line += text("\n    CSG nodes: more than %zu operands", static_cast<size_t>(MaxNodeOperands));
                }
                if (matricesApart > 0)
                {
                    line += text(
                        "\n    %zu rays hit the operands with matrices elsewhere, ", static_cast<size_t>(matricesApart)
                    ) + firstApart;
                }
                Log.info([line] { return line; });
            }
        }
    }
}
