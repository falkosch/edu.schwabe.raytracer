#include "scenemodel_tests.h"

#include <raytracing/geometry/partitioning/treebalancer/ObjectSAHKDTreeBalancer.h>
#include <raytracing/geometry/partitioning/treetraverser/WideKDTreeTraverser.h>
#include <scenemodel/plant_damage.h>

#include <cmath>
#include <set>

namespace scenemodel::test
{
    using raytracer::PlantPlace;
    using raytracer::TreeFall;

    namespace
    {
        [[nodiscard]] Float number(const double value) noexcept
        {
            return static_cast<Float>(value);
        }

        // Level ground of 100 by 100, a wood of one kind on it, a tree every few metres
        struct Wood
        {
            raytracer::LandscapeParameters landscape;
            std::unique_ptr<raytracer::Mesh> ground;
            std::vector<PlantsModel> kinds;
            std::vector<PlantPlace> places;
            StormModel storm;

            Wood()
            {
                landscape.size = Float2(number(100));
                landscape.height = Zero<Float>();
                landscape.resolution = 16;
                ground = raytracer::Mesh::buildLandscapeMesh(
                    raytracer::HeightGrid(landscape.size, 16), One<Float>(),
                    std::make_unique<raytracer::WideKDTreeTraverser<raytracer::FacetIntersection>>(),
                    std::make_unique<raytracer::ObjectSAHKDTreeBalancer>()
                );
                auto& kind = kinds.emplace_back();
                kind.plant = treePreset(TreePreset::Conifer);
                kind.plant.form.tree.height = number(15);
                kind.plant.form.tree.trunkRadius = number(0.15);
                kind.variants = 3;
                for (auto row = 0; row < 24; ++row)
                {
                    for (auto column = 0; column < 24; ++column)
                    {
                        PlantPlace place;
                        place.position = Float4(
                            number(-46 + 4 * column + row % 2), Zero<Float>(), number(-46 + 4 * row), One<Float>()
                        );
                        place.size = One<Float>();
                        place.turn = number(7 * column);
                        place.variant = static_cast<UInt_32>((row + column) % 3);
                        places.push_back(place);
                    }
                }
            }

            [[nodiscard]] std::vector<PlantFate> fates(const std::vector<Float2>& others = {})
            {
                const std::vector radii(kinds.size(), number(1.5));
                auto standing = standingTrunks(kinds, landscape.size, places, others);
                return damagePlants(kinds, storm, *ground, landscape, radii, standing, places);
            }

            [[nodiscard]] std::vector<raytracer::TreeDamage> damages()
            {
                std::vector<raytracer::TreeDamage> found;
                for (const auto& fate : fates())
                {
                    found.push_back(fate.damage);
                }
                return found;
            }
        };
    }

    TEST_CLASS (PlantDamageTest)
    {
        public
        :
        TEST_METHOD(aWoodWithoutDeathOrStormStaysAsItIs)
        {
            Wood wood;
            for (const auto& damage : wood.damages())
            {
                Assert::IsTrue(damage.isNone(), L"none", LINE_INFO());
            }
            for (const auto& place : wood.places)
            {
                Assert::AreEqual(Zero<Float>(), place.pitch, L"upright", LINE_INFO());
            }
        }

        TEST_METHOD(aShareOfTheTreesIsDeadInEveryStage)
        {
            Wood wood;
            wood.kinds[0].dead = number(0.3);
            const auto damages = wood.damages();
            auto dead = 0;
            std::set<Float> stages;
            for (const auto& damage : damages)
            {
                dead += damage.decay > Zero<Float>() ? 1 : 0;
                stages.insert(damage.decay);
                Assert::IsTrue(damage.fall == TreeFall::Standing, L"no storm", LINE_INFO());
            }
            // (some of them died so lately that they still look alive)
            Assert::AreEqual(0.27, static_cast<double>(dead) / static_cast<double>(damages.size()), 0.06, L"the share",
                             LINE_INFO());
            Assert::IsTrue(stages.size() > 5 && stages.size() <= 8, L"in steps", LINE_INFO());
        }

        TEST_METHOD(whatAStormFelledLiesDownwindBesideTheOthers)
        {
            Wood wood;
            wood.storm = {.speed = number(19), .direction = number(250), .yearsAgo = number(10)};
            raytracer::LevelClearing house;
            for (const auto& [px, pz] : {std::pair{-10.0, -8.0}, {10.0, -8.0}, {10.0, 8.0}, {-10.0, 8.0}})
            {
                house.outline.emplace_back(number(px), number(pz));
            }
            wood.landscape.clearings = {house};
            std::erase_if(wood.places, [](const PlantPlace& place)
            {
                return std::abs(x(place.position)) < number(12) && std::abs(z(place.position)) < number(10);
            });
            const auto before = wood.places;
            const auto damages = wood.damages();
            auto uprooted = 0;
            auto snapped = 0;
            for (auto index = Zero<ASizeT>(); index < damages.size(); ++index)
            {
                const auto& place = wood.places[index];
                const auto& damage = damages[index];
                Assert::IsTrue(allTrue(place.position == before[index].position), L"where it stood", LINE_INFO());
                if (damage.fall == TreeFall::Standing)
                {
                    Assert::IsTrue(place.turn == before[index].turn && place.pitch == Zero<Float>(), L"stands",
                                   LINE_INFO());
                    continue;
                }
                uprooted += damage.fall == TreeFall::Uprooted ? 1 : 0;
                snapped += damage.fall == TreeFall::Snapped ? 1 : 0;
                Assert::IsTrue(damage.decay > Zero<Float>(), L"dead since", LINE_INFO());
                // the wind blew towards -20 degrees from +x, and it falls towards its own +x
                Assert::IsTrue(std::abs(-place.turn + number(20)) <= number(35.01), L"downwind", LINE_INFO());
                const auto angle = -place.turn * Pi<Float>() / number(180);
                for (auto along = One<Float>(); along <= number(15); along += Half<Float>())
                {
                    const auto px = x(place.position) + along * vectorization::cos(angle);
                    const auto pz = z(place.position) + along * vectorization::sin(angle);
                    Assert::IsTrue(std::abs(px) < number(50) && std::abs(pz) < number(50), L"on it", LINE_INFO());
                    Assert::IsTrue(std::abs(px) > number(10) || std::abs(pz) > number(8), L"not the house",
                                   LINE_INFO());
                    for (auto other = Zero<ASizeT>(); other < damages.size(); ++other)
                    {
                        const auto& foot = wood.places[other].position;
                        Assert::IsTrue(
                            other == index || std::hypot(px - x(foot), pz - z(foot)) > number(0.3), L"no other's foot",
                            LINE_INFO()
                        );
                    }
                }
            }
            Assert::IsTrue(uprooted > 10 && snapped > 3, L"both", LINE_INFO());
            Assert::IsTrue(uprooted + snapped < static_cast<int>(damages.size() / 2), L"most stand", LINE_INFO());
        }

        // A clearing across the wood: those that stand behind it, seen from where the wind comes, fall first, while the
        // same trees deep within a wood without it mostly stand
        TEST_METHOD(aStormFellsMoreBehindAGap)
        {
            const auto felled = [](const bool gap, const double from, const double to)
            {
                Wood wood;
                // (from +x: it blows towards -x)
                wood.storm = {.speed = number(15), .direction = number(90), .yearsAgo = One<Float>()};
                if (gap)
                {
                    // (two heights of the trees wide)
                    std::erase_if(wood.places, [](const PlantPlace& place)
                    {
                        return x(place.position) > number(-10) && x(place.position) < number(20);
                    });
                }
                const auto damages = wood.damages();
                auto count = 0;
                auto all = 0;
                for (auto index = Zero<ASizeT>(); index < damages.size(); ++index)
                {
                    if (const auto at = x(wood.places[index].position); at > number(from) && at < number(to))
                    {
                        ++all;
                        count += damages[index].fall != TreeFall::Standing ? 1 : 0;
                    }
                }
                return static_cast<double>(count) / static_cast<double>(all);
            };
            const auto sheltered = felled(false, -20, -10);
            const auto behind = felled(true, -20, -10);
            Assert::IsTrue(behind > 2.0 * sheltered, std::format(L"{} and {}", behind, sheltered).c_str(),
                           LINE_INFO());
        }

        TEST_METHOD(whatWasTornOutLeavesAPitAndDeadWoodGetsMoss)
        {
            Wood wood;
            wood.storm = {.speed = number(19), .direction = number(250), .yearsAgo = Two<Float>()};
            wood.kinds[0].dead = number(0.3);
            const auto fates = wood.fates();
            auto pits = 0;
            for (auto index = Zero<ASizeT>(); index < fates.size(); ++index)
            {
                const auto& [damage, moss, pit] = fates[index];
                const auto& place = wood.places[index];
                Assert::IsTrue(pit.has_value() == (damage.fall == TreeFall::Uprooted), L"a pit", LINE_INFO());
                // (what died within the last days has hardly any)
                Assert::IsTrue(moss <= Zero<Float>() || damage.decay >= Zero<Float>(), L"dead", LINE_INFO());
                Assert::IsTrue(damage.fall == TreeFall::Standing || moss > Zero<Float>(), L"moss", LINE_INFO());
                if (pit)
                {
                    ++pits;
                    Assert::IsTrue(allTrue(pit->foot == Float2(x(place.position), z(place.position))), L"its foot",
                                   LINE_INFO());
                    Assert::AreEqual(-place.turn, pit->direction, number(1e-3), L"its way", LINE_INFO());
                    Assert::AreEqual(number(4.7 * 0.15), pit->radius, number(1e-3), L"its size", LINE_INFO());
                    Assert::AreEqual(number(4.0 / 6.0), pit->bare, number(1e-3), L"some litter", LINE_INFO());
                }
            }
            Assert::IsTrue(pits > 5, L"some", LINE_INFO());

            // where it is dry none grows
            wood.kinds[0].plant.form.tree.condition.mossYears = Zero<Float>();
            for (const auto& fate : wood.fates())
            {
                Assert::AreEqual(Zero<Float>(), fate.moss, L"dry", LINE_INFO());
            }
        }

        TEST_METHOD(droughtHitsTheVariantsUnevenly)
        {
            Wood wood;
            wood.kinds[0].plant.form.tree.condition.drought = number(0.3);
            const auto fates = wood.fates();
            for (auto index = Zero<ASizeT>(); index < fates.size(); ++index)
            {
                const auto variant = static_cast<int>(wood.places[index].variant);
                Assert::AreEqual(number(0.1 + 0.2 * variant), fates[index].damage.dried, number(1e-5), L"by variant",
                                 LINE_INFO());
            }
        }

        TEST_METHOD(eachTreeKeepsItsFateWhereItStands)
        {
            // a tree's chances follow from where it stands: other trees far away don't change them
            Wood wood;
            wood.kinds[0].dead = number(0.3);
            const auto all = wood.damages();
            Wood fewer;
            fewer.kinds[0].dead = number(0.3);
            fewer.places.erase(fewer.places.begin(), fewer.places.begin() + 100);
            const auto rest = fewer.damages();
            for (auto index = Zero<ASizeT>(); index < rest.size(); ++index)
            {
                Assert::IsTrue(rest[index] == all[index + 100], L"the same", LINE_INFO());
            }
        }

        TEST_METHOD(bushesAndStonesBend)
        {
            Wood wood;
            wood.storm.speed = number(60);
            wood.kinds[0].plant = treePreset(TreePreset::Bush);
            for (const auto& damage : wood.damages())
            {
                Assert::IsTrue(damage.isNone(), L"a bush", LINE_INFO());
            }
            wood.kinds[0].plant = PlantModel{};
            wood.kinds[0].dead = One<Float>();
            for (const auto& damage : wood.damages())
            {
                Assert::IsTrue(damage.isNone(), L"a stone", LINE_INFO());
            }
        }
    };
}
