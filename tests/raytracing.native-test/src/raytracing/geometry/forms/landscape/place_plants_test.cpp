#include "raytracing_tests.h"

#include "raytracing/geometry/forms/Box.h"
#include "raytracing/geometry/forms/landscape/generate_landscape.h"
#include "raytracing/geometry/forms/landscape/ground_at.h"
#include "raytracing/geometry/forms/landscape/level_clearings.h"
#include "raytracing/geometry/forms/landscape/outline_distances.h"
#include "raytracing/geometry/forms/landscape/place_plants.h"
#include "raytracing/geometry/partitioning/treebalancer/ObjectSAHKDTreeBalancer.h"
#include "raytracing/geometry/partitioning/treetraverser/WideKDTreeTraverser.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <vector>

namespace raytracer::test
{
    namespace
    {
        [[nodiscard]] LandscapeParameters hills()
        {
            LandscapeParameters parameters;
            parameters.size = Float2(static_cast<Float>(20), static_cast<Float>(12));
            parameters.height = static_cast<Float>(3);
            parameters.erosion = Zero<Float>();
            parameters.resolution = 64;
            LevelClearing site;
            for (const auto& [px, pz] : {std::pair{-3.0, -2.0}, {2.0, -3.0}, {4.0, 2.0}, {-1.0, 1.0}})
            {
                site.outline.emplace_back(static_cast<Float>(px), static_cast<Float>(pz));
            }
            site.margin = static_cast<Float>(0.3);
            site.blend = One<Float>();
            parameters.clearings = {site};
            return parameters;
        }

        [[nodiscard]] std::unique_ptr<Mesh> meshOf(const LandscapeParameters& parameters)
        {
            auto ground = generateGround(parameters);
            static_cast<void>(levelClearings(ground, parameters.clearings));
            return Mesh::buildLandscapeMesh(
                ground, parameters.depth, std::make_unique<WideKDTreeTraverser<FacetIntersection>>(),
                std::make_unique<ObjectSAHKDTreeBalancer>()
            );
        }

        [[nodiscard]] PlantSpread trees()
        {
            PlantSpread kind;
            kind.density = static_cast<Float>(0.8);
            kind.spacing = static_cast<Float>(0.7);
            kind.leastSize = Half<Float>();
            kind.mostSize = static_cast<Float>(1.5);
            kind.crownRadius = static_cast<Float>(0.6);
            kind.variants = 3;
            return kind;
        }

        [[nodiscard]] PlantSpread grass()
        {
            PlantSpread kind;
            kind.seed = 7;
            kind.density = static_cast<Float>(9);
            kind.spacing = static_cast<Float>(0.1);
            kind.crownRadius = static_cast<Float>(0.05);
            return kind;
        }

        [[nodiscard]] Float apart(const PlantPlace& a, const PlantPlace& b)
        {
            const auto offset = a.position - b.position;
            return std::hypot(x(offset), z(offset));
        }

        [[nodiscard]] bool standsAmong(const PlantPlace& plant, const std::vector<PlantPlace>& places)
        {
            return std::ranges::any_of(places, [&](const PlantPlace& other)
            {
                return allTrue(plant.position == other.position) && plant.turn == other.turn && plant.size == other.size
                    && plant.variant == other.variant;
            });
        }
    }

    TEST_CLASS(PlacePlantsTest)
    {
        TEST_METHOD(plantsStandBesideTheOpeningsOfTheCuts)
        {
            auto parameters = hills();
            const auto box = [](const double x, const double y, const double z, const double side, const double height)
            {
                TransformInfo transform;
                transform.translation = Float3(static_cast<Float>(x), static_cast<Float>(y), static_cast<Float>(z));
                transform.scale = Float3(static_cast<Float>(side), static_cast<Float>(height),
                                         static_cast<Float>(side));
                return CSGLayerOperand(std::make_unique<Box>(), transform, false);
            };
            const std::vector kinds{trees(), grass()};
            for (const auto seed : {1u, 2u, 3u, 4u, 5u, 6u})
            {
                parameters.seed = seed;
                const auto mesh = meshOf(parameters);
                const auto bottom = static_cast<double>(y(mesh->getBounding().minimum));
                // a pit open to the sky and a cellar under the ground
                std::vector<CSGLayerOperand> solids;
                solids.push_back(box(-6, 1.5, 3, 1.2, 4));
                const CSGLayer pit(std::move(solids));
                solids.clear();
                solids.push_back(box(-6, bottom + 0.1, 3, 1.2, 0.05));
                const CSGLayer cellar(std::move(solids));

                const auto all = placePlants(*mesh, parameters.size, parameters.clearings, kinds);
                const auto above = placePlants(*mesh, parameters.size, parameters.clearings, kinds, &cellar);
                Assert::AreEqual(all.size(), above.size(), L"nothing opens the ground", LINE_INFO());
                const auto beside = placePlants(*mesh, parameters.size, parameters.clearings, kinds, &pit);
                Assert::IsTrue(beside.size() < all.size() && beside.size() > all.size() / 2, L"fewer", LINE_INFO());
                for (const auto& plant : beside)
                {
                    const auto radius = kinds[plant.kind].crownRadius * plant.size;
                    const auto outside = std::max(
                        std::abs(x(plant.position) + static_cast<Float>(6)),
                        std::abs(z(plant.position) - static_cast<Float>(3))
                    ) - static_cast<Float>(1.2);
                    // (the circle's points are up to a 32nd of it from the corner of a pit)
                    Assert::IsTrue(outside > static_cast<Float>(0.85) * radius, L"its crown beside the pit",
                                   LINE_INFO());
                }
                // away from the pit they stand where they stood
                const auto isFar = [](const PlantPlace& plant)
                {
                    const auto across = x(plant.position) + static_cast<Float>(6);
                    return std::hypot(across, z(plant.position) - static_cast<Float>(3)) > static_cast<Float>(6);
                };
                Assert::IsTrue(
                    std::ranges::all_of(beside, [&](const PlantPlace& plant)
                    {
                        return !isFar(plant) || standsAmong(plant, all);
                    }) && std::ranges::count_if(beside, isFar) == std::ranges::count_if(all, isFar), L"the others stay",
                    LINE_INFO()
                );
            }
        }

        TEST_METHOD(plantsStandOnTheGroundBesideTheClearings)
        {
            auto parameters = hills();
            for (const auto seed : {1u, 2u, 3u, 4u, 5u, 6u})
            {
                parameters.seed = seed;
                const auto mesh = meshOf(parameters);
                const auto& clearing = parameters.clearings[0];
                for (const auto plantSeed : {1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u})
                {
                    std::array kinds{trees(), grass()};
                    kinds[0].seed = plantSeed;
                    kinds[1].seed = plantSeed + 100u;
                    const auto places = placePlants(*mesh, parameters.size, parameters.clearings, kinds);
                    Assert::IsTrue(places.size() > ASizeT{1000}, L"plants", LINE_INFO());
                    for (const auto& place : places)
                    {
                        const auto& kind = kinds[place.kind];
                        const auto distance = x1(outlineDistances(
                            clearing.outline, Float8(x(place.position)), Float8(z(place.position))
                        ));
                        Assert::IsTrue(
                            distance >= clearing.margin + kind.crownRadius * place.size, L"no crown in it", LINE_INFO()
                        );
                        Assert::IsTrue(place.size >= kind.leastSize && place.size <= kind.mostSize, L"size",
                                       LINE_INFO());
                        Assert::IsTrue(place.variant < kind.variants, L"variant", LINE_INFO());
                        Assert::IsTrue(
                            std::abs(x(place.position)) <= static_cast<Float>(10)
                                && std::abs(z(place.position)) <= static_cast<Float>(6), L"on the landscape",
                                LINE_INFO()
                        );
                        const auto from = place.position + OneY<Float4>();
                        const auto down = RayCast(
                            Ray(from, -OneY<Float4>()), Zero<Float4::VectorBoolType>(), Size2(0, 0),
                            static_cast<Float>(100)
                        );
                        FacetIntersection hit;
                        Assert::AreEqual(
                            One<Float>(), mesh->findNearestIntersection(down, nullptr, hit), static_cast<Float>(1e-4),
                            L"on the ground", LINE_INFO()
                        );
                    }
                }
            }
        }

        TEST_METHOD(keepTheirDistance)
        {
            const auto parameters = hills();
            const auto mesh = meshOf(parameters);
            const std::array kinds{trees(), grass()};
            const auto places = placePlants(*mesh, parameters.size, parameters.clearings, kinds);
            for (auto index = Zero<ASizeT>(); index < places.size(); ++index)
            {
                for (auto before = Zero<ASizeT>(); before < index; ++before)
                {
                    Assert::IsTrue(
                        apart(places[index], places[before]) >= kinds[places[index].kind].spacing, L"apart", LINE_INFO()
                    );
                }
            }
        }

        TEST_METHOD(theDensityTellsHowManyThereAre)
        {
            const auto parameters = hills();
            const auto mesh = meshOf(parameters);
            for (const auto density : {0.3, 1.0, 1.7, 5.0, 40.0})
            {
                PlantSpread kind;
                kind.density = static_cast<Float>(density);
                const auto places = placePlants(*mesh, parameters.size, {}, std::span(&kind, 1));
                const auto expected = density * 240.0;
                Assert::AreEqual(
                    expected, static_cast<double>(places.size()), 4.0 * std::sqrt(expected), L"plants", LINE_INFO()
                );
            }
            PlantSpread none;
            Assert::IsTrue(placePlants(*mesh, parameters.size, {}, std::span(&none, 1)).empty(), L"none", LINE_INFO());
        }

        TEST_METHOD(growWhereTheGroundSuitsThem)
        {
            const auto parameters = hills();
            const auto mesh = meshOf(parameters);
            auto kind = grass();
            kind.lowest = One<Float>();
            kind.highest = static_cast<Float>(1.8);
            kind.flattest = static_cast<Float>(5);
            kind.steepest = static_cast<Float>(25);
            const auto places = placePlants(*mesh, parameters.size, {}, std::span(&kind, 1));
            Assert::IsTrue(places.size() > ASizeT{50}, L"some", LINE_INFO());
            for (const auto& place : places)
            {
                Assert::IsTrue(y(place.position) >= kind.lowest && y(place.position) <= kind.highest, L"height",
                               LINE_INFO());
            }
            // without limits those are there too, and others
            auto anywhere = grass();
            anywhere.spacing = Zero<Float>();
            const auto all = placePlants(*mesh, parameters.size, {}, std::span(&anywhere, 1));
            Assert::IsTrue(all.size() > Two<ASizeT>() * places.size(), L"more", LINE_INFO());
            Assert::IsTrue(
                std::ranges::all_of(places, [&](const PlantPlace& place) { return standsAmong(place, all); }),
                L"the same places", LINE_INFO()
            );
        }

        TEST_METHOD(aHigherDensityAndMoreKindsMoveNone)
        {
            const auto parameters = hills();
            const auto mesh = meshOf(parameters);
            auto few = trees();
            few.density = static_cast<Float>(0.3);
            auto more = few;
            more.density = static_cast<Float>(0.7);
            const std::array kinds{more, grass()};
            const auto before = placePlants(*mesh, parameters.size, {}, std::span(&few, 1));
            const auto after = placePlants(*mesh, parameters.size, {}, kinds);
            auto stayed = Zero<ASizeT>();
            for (const auto& place : before)
            {
                stayed += standsAmong(place, after) ? 1 : 0;
            }
            Assert::IsTrue(before.size() > ASizeT{40}, L"some", LINE_INFO());
            Assert::AreEqual(before.size(), stayed, L"all of them", LINE_INFO());
        }

        TEST_METHOD(kindsOfOneSeedHavePlacesOfTheirOwn)
        {
            const auto parameters = hills();
            const auto ground = meshOf(parameters);
            auto kind = trees();
            kind.spacing = Zero<Float>();
            const std::vector kinds{kind, kind, kind};
            const auto places = placePlants(*ground, parameters.size, parameters.clearings, kinds);
            for (auto index = Zero<ASizeT>(); index < places.size(); ++index)
            {
                for (auto other = index + 1; other < places.size(); ++other)
                {
                    Assert::IsTrue(apart(places[index], places[other]) > Zero<Float>(), L"another place", LINE_INFO());
                }
            }
            // and the first stand where they would alone
            const auto alone = placePlants(*ground, parameters.size, parameters.clearings, std::vector{kind});
            Assert::IsTrue(
                std::ranges::all_of(alone, [&](const PlantPlace& plant) { return standsAmong(plant, places); }),
                L"the first kind", LINE_INFO()
            );
        }

        TEST_METHOD(aSeedGivesTheSamePlantsWithEachCompiler)
        {
            const auto parameters = hills();
            const auto mesh = meshOf(parameters);
            const std::array kinds{trees(), grass()};
            const auto places = placePlants(*mesh, parameters.size, parameters.clearings, kinds);
#ifndef VECTORIZATION_HIGH_PRECISION
            auto sum = std::uint64_t{14695981039346656037u};
            for (const auto& place : places)
            {
                for (const auto value : {x(place.position), y(place.position), z(place.position), place.turn,
                                         place.size})
                {
                    std::uint32_t bits{};
                    std::memcpy(&bits, &value, sizeof bits);
                    sum = (sum ^ bits) * 1099511628211u;
                }
            }
            Assert::AreEqual(std::uint64_t{8469041395496781956u}, sum, L"checksum", LINE_INFO());
#endif
            auto other = kinds;
            ++other[0].seed;
            const auto elsewhere = placePlants(*mesh, parameters.size, parameters.clearings, other);
            Assert::IsFalse(standsAmong(places.front(), elsewhere), L"another seed", LINE_INFO());
        }

        TEST_METHOD(noMoreThanTheMost)
        {
            const auto parameters = hills();
            const auto mesh = meshOf(parameters);
            PlantSpread kind;
            kind.density = static_cast<Float>(1e30);
            Assert::AreEqual(
                ASizeT{500}, placePlants(*mesh, parameters.size, {}, std::span(&kind, 1), nullptr, 500).size(), L"most",
                LINE_INFO()
            );
        }
    };
}
