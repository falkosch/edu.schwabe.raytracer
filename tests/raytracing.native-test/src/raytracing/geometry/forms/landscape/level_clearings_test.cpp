#include "raytracing_tests.h"

#include "../form_ray_checks.h"

#include "raytracing/geometry/forms/landscape/generate_landscape.h"
#include "raytracing/geometry/forms/landscape/level_clearings.h"
#include "raytracing/geometry/forms/meshes/Mesh.h"
#include "raytracing/geometry/partitioning/treebalancer/ObjectSAHKDTreeBalancer.h"
#include "raytracing/geometry/partitioning/treetraverser/WideKDTreeTraverser.h"

#include <cmath>
#include <vector>

namespace raytracer::test
{
    namespace
    {
        [[nodiscard]] Float2 at(const double x, const double z)
        {
            return Float2(static_cast<Float>(x), static_cast<Float>(z));
        }

        // A rectangle around a middle, turned
        [[nodiscard]] std::vector<Float2>
        rectangle(const double x, const double z, const double halfX, const double halfZ, const double angle)
        {
            std::vector<Float2> corners;
            for (const auto& [u, v] : {std::pair{-1.0, -1.0}, {1.0, -1.0}, {1.0, 1.0}, {-1.0, 1.0}})
            {
                corners.push_back(at(
                    x + u * halfX * std::cos(angle) - v * halfZ * std::sin(angle),
                    z + u * halfX * std::sin(angle) + v * halfZ * std::cos(angle)
                ));
            }
            return corners;
        }

        [[nodiscard]] LandscapeParameters landscape(const UInt_32 seed)
        {
            LandscapeParameters parameters;
            parameters.seed = seed;
            parameters.resolution = 64;
            parameters.height = static_cast<Float>(3);
            return parameters;
        }

        // The ground's height by a ray from above
        [[nodiscard]] Float heightAt(const Mesh& mesh, const Float2& place)
        {
            constexpr auto above = static_cast<Float>(50);
            return above - nearestDistance(
                mesh, rayCast(Float4(x(place), above, y(place), One<Float>()), -OneY<Float4>())
            );
        }

        [[nodiscard]] std::unique_ptr<Mesh> meshOf(const HeightGrid& ground)
        {
            return Mesh::buildLandscapeMesh(
                ground, One<Float>(), std::make_unique<WideKDTreeTraverser<FacetIntersection>>(),
                std::make_unique<ObjectSAHKDTreeBalancer>()
            );
        }
    }

    TEST_CLASS(LevelClearingsTest)
    {
        TEST_METHOD(noGroundStandsAboveAClearing)
        {
            constexpr auto tolerance = static_cast<Float>(1e-4);
            for (auto seed = 1u; seed <= 40u; ++seed)
            {
                // a turned house, one smaller than a cell, and a wedge with a corner that bends inwards
                const auto angle = 0.37 * seed;
                const auto height = static_cast<Float>(0.05 * seed);
                auto parameters = landscape(seed);
                parameters.clearings = {
                    {.outline = rectangle(-2.0, 1.0, 1.2, 0.7, angle), .blend = One<Float>(), .height = height},
                    {.outline = rectangle(2.5, -2.5, 0.03, 0.02, angle), .height = height},
                    {.outline = {at(1, 1), at(4, 1), at(2, 2), at(1, 4)}, .margin = static_cast<Float>(0.1),
                     .blend = Half<Float>(), .height = height}
                };
                const auto mesh = meshOf(generateLandscape(parameters));
                for (auto u = -20; u <= 20; ++u)
                {
                    for (auto v = -20; v <= 20; ++v)
                    {
                        const auto alongX = 1.2 * u / 20.0;
                        const auto alongZ = 0.7 * v / 20.0;
                        const auto house = at(
                            -2.0 + alongX * std::cos(angle) - alongZ * std::sin(angle),
                            1.0 + alongX * std::sin(angle) + alongZ * std::cos(angle)
                        );
                        Assert::AreEqual(height, heightAt(*mesh, house), tolerance, L"the house", LINE_INFO());
                    }
                }
                Assert::AreEqual(height, heightAt(*mesh, at(2.5, -2.5)), tolerance, L"a post", LINE_INFO());
                for (const auto& place : {at(1.01, 1.01), at(3.8, 1.02), at(1.9, 1.9), at(1.02, 3.8), at(0.95, 2.0)})
                {
                    Assert::AreEqual(height, heightAt(*mesh, place), tolerance, L"the wedge", LINE_INFO());
                }
            }
        }

        TEST_METHOD(blendsIntoTheGroundAndLeavesTheRest)
        {
            auto parameters = landscape(3);
            const auto ground = generateGround(parameters);
            parameters.clearings = {
                {.outline = rectangle(0, 0, 1, 1, 0), .blend = One<Float>(), .height = static_cast<Float>(5)}
            };
            const auto levelled = generateLandscape(parameters);
            auto between = Zero<ASizeT>();
            for (auto j = Zero<ASizeT>(); j < ground.getRows(); ++j)
            {
                for (auto i = Zero<ASizeT>(); i < ground.getColumns(); ++i)
                {
                    const auto point = j * ground.getStride() + i;
                    const auto beyondX = max(std::abs(ground.getXs()[point]) - One<Float>(), Zero<Float>());
                    const auto beyondZ = max(std::abs(ground.getZs()[point]) - One<Float>(), Zero<Float>());
                    const auto distance = length(Float2(beyondX, beyondZ));
                    const auto before = ground.getHeights()[point];
                    const auto after = levelled.getHeights()[point];
                    if (distance == Zero<Float>())
                    {
                        Assert::AreEqual(static_cast<Float>(5), after, L"level", LINE_INFO());
                    }
                    else if (distance > static_cast<Float>(1.5))
                    {
                        Assert::AreEqual(before, after, L"as it was", LINE_INFO());
                    }
                    else
                    {
                        Assert::IsTrue(after >= before && after <= static_cast<Float>(5), L"between", LINE_INFO());
                        between += after > before && after < static_cast<Float>(5) ? One<ASizeT>() : Zero<ASizeT>();
                    }
                }
            }
            Assert::IsTrue(between > static_cast<ASizeT>(100), L"a slope between them", LINE_INFO());
        }

        TEST_METHOD(withoutAHeightItTakesTheMeanOfItsGround)
        {
            auto parameters = landscape(5);
            const auto ground = generateGround(parameters);
            parameters.clearings = {{.outline = rectangle(1, -1, 2, 1, 0)}};
            const auto levelled = generateLandscape(parameters);
            auto sum = Zero<Float>();
            auto count = Zero<Float>();
            auto level = Zero<Float>();
            for (auto j = Zero<ASizeT>(); j < ground.getRows(); ++j)
            {
                for (auto i = Zero<ASizeT>(); i < ground.getColumns(); ++i)
                {
                    const auto point = j * ground.getStride() + i;
                    if (ground.getHeights()[point] != levelled.getHeights()[point])
                    {
                        sum += ground.getHeights()[point];
                        count += One<Float>();
                        level = levelled.getHeights()[point];
                    }
                }
            }
            Assert::AreEqual(sum / count, level, static_cast<Float>(1e-2), L"the mean", LINE_INFO());

            // off the landscape there is nothing to level
            auto outside = landscape(5);
            outside.clearings = {{.outline = rectangle(100, 100, 1, 1, 0)}};
            Assert::IsTrue(generateLandscape(outside).getHeights() == ground.getHeights(), L"outside", LINE_INFO());
        }

        TEST_METHOD(whereClearingsOverlapTheLowestCounts)
        {
            auto parameters = landscape(7);
            const auto low = static_cast<Float>(0.4);
            const auto high = static_cast<Float>(2);
            const LevelClearing first{
                .outline = rectangle(-0.5, 0, 1.5, 1, 0), .blend = One<Float>(), .height = high
            };
            const LevelClearing second{.outline = rectangle(1, 0, 1.5, 1, 0), .blend = One<Float>(), .height = low};
            parameters.clearings = {first, second};
            const auto oneWay = generateLandscape(parameters);
            const auto mesh = meshOf(oneWay);
            constexpr auto tolerance = static_cast<Float>(1e-4);
            Assert::AreEqual(low, heightAt(*mesh, at(0.5, 0)), tolerance, L"both", LINE_INFO());
            Assert::AreEqual(low, heightAt(*mesh, at(2, 0)), tolerance, L"the lower", LINE_INFO());
            Assert::AreEqual(high, heightAt(*mesh, at(-1.5, 0)), tolerance, L"the higher", LINE_INFO());
        }
    };
}
