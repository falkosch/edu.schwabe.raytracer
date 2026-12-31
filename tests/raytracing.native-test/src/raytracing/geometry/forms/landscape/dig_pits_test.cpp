#include "raytracing_tests.h"

#include "raytracing/geometry/forms/landscape/PitProfile.h"
#include "raytracing/geometry/forms/landscape/dig_pits.h"
#include "raytracing/geometry/forms/landscape/generate_landscape.h"
#include "raytracing/geometry/forms/landscape/ground_at.h"
#include "raytracing/geometry/forms/landscape/settle_plants.h"
#include "raytracing/geometry/forms/meshes/Mesh.h"
#include <raytracing/geometry/forms/meshes/facets.h>
#include "raytracing/geometry/partitioning/treebalancer/ObjectSAHKDTreeBalancer.h"
#include "raytracing/geometry/partitioning/treetraverser/WideKDTreeTraverser.h"

#include <algorithm>
#include <cmath>
#include <vector>

namespace raytracer::test
{
    namespace
    {
        [[nodiscard]] Float number(const double value) noexcept
        {
            return static_cast<Float>(value);
        }

        [[nodiscard]] GroundPit pitAt(const double x, const double z, const double radius, const double direction)
        {
            GroundPit pit;
            pit.foot = Float2(number(x), number(z));
            pit.radius = number(radius);
            pit.depth = number(0.5 * radius);
            pit.direction = number(direction);
            pit.bare = One<Float>();
            return pit;
        }

        [[nodiscard]] LandscapeParameters hills(const UInt_32 resolution)
        {
            LandscapeParameters parameters;
            parameters.size = Float2(number(20), number(16));
            parameters.resolution = resolution;
            return parameters;
        }

        [[nodiscard]] std::unique_ptr<Mesh> meshOf(const HeightGrid& ground, const DugGround& dug = {})
        {
            return Mesh::buildLandscapeMesh(
                ground, One<Float>(), std::make_unique<WideKDTreeTraverser<FacetIntersection>>(),
                std::make_unique<ObjectSAHKDTreeBalancer>(), dug
            );
        }

        [[nodiscard]] Float heightAt(const Mesh& ground, const Float x, const Float z)
        {
            const auto found = groundAt(ground, x, z);
            Assert::IsTrue(found.has_value(), L"ground", LINE_INFO());
            return found->first;
        }
    }

    TEST_CLASS(DigPitsTest)
    {
        TEST_METHOD(theGroundStaysClosed)
        {
            // cells wider than a pit and finer than its parts, pits of all sizes over each other and at the edges
            for (const auto resolution : {2u, 4u, 8u, 33u, 160u})
            {
                auto ground = generateLandscape(hills(resolution));
                const auto cells = (ground.getColumns() - One<ASizeT>()) * (ground.getRows() - One<ASizeT>());
                std::vector<GroundPit> pits{
                    pitAt(1, 1, 1.2, 30), pitAt(2.2, 0.4, 0.5, 200), pitAt(-6, 3, 0.8, -70), pitAt(9.8, 1, 1, 0),
                    pitAt(-9.9, -7.9, 1.5, 120), pitAt(0, 7.8, 0.9, 90)
                };
                pits[1].crumbled = Half<Float>();
                pits[2].crumbled = One<Float>();
                const auto dug = digPits(ground, pits);
                // (a grid of two cells has none within its edges)
                Assert::AreEqual(resolution > 2u, !dug.cells.empty(), L"dug", LINE_INFO());
                Assert::AreEqual(dug.facets.size(), dug.bare.size(), L"each one's", LINE_INFO());
                for (auto index = One<ASizeT>(); index < dug.cells.size(); ++index)
                {
                    Assert::IsTrue(dug.cells[index - 1] < dug.cells[index], L"in order, once", LINE_INFO());
                    Assert::IsTrue(dug.cells[index] < cells, L"a cell", LINE_INFO());
                }
                const auto mesh = meshOf(ground, dug);
                std::vector<Float4> corners;
                std::vector<UInt3> indices;
                for (const auto& facet : mesh->getFacets())
                {
                    const auto first = static_cast<UInt_32>(corners.size());
                    corners.insert(corners.end(), {facet.v0, facet.v1, facet.v2});
                    indices.emplace_back(first, first + 1u, first + 2u);
                }
                Assert::IsTrue(isClosedSurface(corners, indices), L"closed", LINE_INFO());
            }
        }

        TEST_METHOD(aPitHasTheShapeOfItsProfile)
        {
            for (const auto resolution : {8u, 60u})
            {
                auto pit = pitAt(1, -2, 1.5, 40);
                for (const auto crumbled : {0.0, 0.6})
                {
                    pit.crumbled = number(crumbled);
                    const auto parameters = hills(resolution);
                    const auto before = meshOf(generateLandscape(parameters));
                    auto ground = generateLandscape(parameters);
                    const auto dug = digPits(ground, std::span(&pit, 1));
                    const auto after = meshOf(ground, dug);
                    const auto profile = PitProfile(pit);
                    auto deepest = Zero<Float>();
                    auto off = Zero<Float>();
                    auto count = 0;
                    for (auto px = number(-9.5); px < number(9.5); px += number(0.13))
                    {
                        for (auto pz = number(-7.5); pz < number(7.5); pz += number(0.17))
                        {
                            const auto shift = heightAt(*after, px, pz) - heightAt(*before, px, pz);
                            const auto expected = x1(profile.shift(Float8(px), Float8(pz)));
                            const auto middle = profile.getMiddle();
                            if (std::hypot(px - x(middle), pz - y(middle)) > profile.getReach() + number(0.4))
                            {
                                Assert::AreEqual(Zero<Float>(), shift, number(2e-5), L"as it was", LINE_INFO());
                                continue;
                            }
                            // (its rim is steep: a few points lie beside it)
                            off += std::abs(shift - expected);
                            ++count;
                            deepest = min(deepest, shift);
                        }
                    }
                    const auto depth = pit.depth * (One<Float>() - Half<Float>() * pit.crumbled);
                    Assert::AreEqual(-depth, deepest, number(0.05) * pit.depth, L"its depth", LINE_INFO());
                    Assert::IsTrue(off / static_cast<Float>(count) < number(0.03) * pit.depth, L"its shape",
                                   LINE_INFO());
                }
            }
        }

        TEST_METHOD(whatCrumblesLiesInThePitAndOnTheMound)
        {
            // the volumes by sums over a grid: as much earth is on the mound and in the pit again as fell off
            auto pit = pitAt(0, 0, 1, 0);
            const auto volumes = [&]
            {
                const auto profile = PitProfile(pit);
                constexpr auto Step = 1.0 / 128.0;
                auto below = 0.0;
                auto above = 0.0;
                for (auto pz = -1.5; pz < 1.5; pz += Step)
                {
                    for (auto px = -1.5; px < 1.5; px += Step)
                    {
                        const auto shift =
                            static_cast<double>(x1(profile.shift(Float8(number(px)), Float8(number(pz)))));
                        below -= std::min(shift, 0.0) * Step * Step;
                        above += std::max(shift, 0.0) * Step * Step;
                    }
                }
                return std::pair(below, above);
            };
            const auto [torn, none] = volumes();
            // half an ellipsoid of the half axes 1, 0.75 and 0.5
            Assert::AreEqual(2.0 / 3.0 * 3.14159265 * 0.75 * 0.5, torn, 0.005, L"the pit", LINE_INFO());
            Assert::AreEqual(0.0, none, 1e-6, L"no mound", LINE_INFO());
            pit.crumbled = number(0.5);
            const auto [left, mound] = volumes();
            Assert::IsTrue(left < 0.8 * torn, L"filled in part", LINE_INFO());
            // (the mound begins within the pit)
            Assert::AreEqual(0.25 * torn, mound, 0.05 * torn, L"the mound", LINE_INFO());
        }

        TEST_METHOD(itsEarthIsBareUntilLitterCoversIt)
        {
            auto pit = pitAt(0, 0, 1.5, 0);
            auto before = ~Zero<ASizeT>();
            for (const auto bare : {1.0, 0.6, 0.2, 0.0})
            {
                pit.bare = number(bare);
                auto ground = generateLandscape(hills(40));
                const auto dug = digPits(ground, std::span(&pit, 1));
                const auto count = static_cast<ASizeT>(std::ranges::count(dug.bare, true));
                Assert::IsTrue(count < before, L"less and less", LINE_INFO());
                before = count;
                const auto mesh = meshOf(ground, dug);
                Assert::AreEqual(bare > 0.0 ? One<ASizeT>() : Zero<ASizeT>(), mesh->getMaterials().size(), L"earth",
                                 LINE_INFO());
                RayCast down(
                    Ray(Float4(number(-0.4), number(20), Zero<Float>(), One<Float>()), -OneY<Float4>()),
                    Zero<Float4::VectorBoolType>(), Size2(0, 0), number(100)
                );
                FacetIntersection hit;
                Assert::IsTrue(mesh->findNearestIntersection(down, nullptr, hit) < number(100), L"hit", LINE_INFO());
                Assert::AreEqual(bare > 0.0 ? One<UInt_32>() : Zero<UInt_32>(), static_cast<UInt_32>(hit.material),
                                 L"in its middle", LINE_INFO());
            }
            Assert::AreEqual(Zero<ASizeT>(), before, L"none", LINE_INFO());
        }

        TEST_METHOD(whatIsTooSmallForTheGridIsLeftOut)
        {
            auto ground = generateLandscape(hills(4));
            const auto heights = ground.getHeights();
            const auto pits = {pitAt(0, 0, 0.1, 0), pitAt(3, 3, 0, 0)};
            Assert::IsTrue(digPits(ground, pits).cells.empty(), L"none", LINE_INFO());
            Assert::IsTrue(digPits(ground, {}).cells.empty(), L"no pits", LINE_INFO());
            Assert::IsTrue(heights == ground.getHeights(), L"as it was", LINE_INFO());
        }

        TEST_METHOD(plantsStandOnTheGroundAsItIs)
        {
            const auto parameters = hills(60);
            auto ground = generateLandscape(parameters);
            const auto before = meshOf(ground);
            const std::vector pits{pitAt(1, 1, 1.5, 0), pitAt(-5, 2, 1, 130)};
            const auto after = meshOf(ground, digPits(ground, pits));
            std::vector<PlantPlace> places;
            const auto plant = [&](const double px, const double pz)
            {
                auto& place = places.emplace_back();
                place.position = Float4(
                    number(px), heightAt(*before, number(px), number(pz)), number(pz), One<Float>()
                );
            };
            // the one that tore the pit, others in it, beside it and far away
            plant(1, 1);
            plant(0.6, 1.2);
            plant(-5.2, 2.1);
            plant(4, 4);
            const auto stood = places;
            settlePlants(pits, parameters.size, places);
            Assert::IsTrue(allTrue(places[0].position == stood[0].position), L"it lies around it", LINE_INFO());
            Assert::IsTrue(allTrue(places[3].position == stood[3].position), L"far away", LINE_INFO());
            for (const auto index : {1, 2, 3})
            {
                const auto& at = places[static_cast<ASizeT>(index)].position;
                Assert::AreEqual(heightAt(*after, x(at), z(at)), y(at), number(0.03), L"on it", LINE_INFO());
            }
            Assert::IsTrue(y(places[1].position) < y(stood[1].position) - number(0.3), L"in the pit", LINE_INFO());
        }
    };
}
