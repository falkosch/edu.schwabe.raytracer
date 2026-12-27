#include "raytracerui_tests.h"

#include <tests/CityPlan.h>

#include <algorithm>
#include <vector>

namespace raytracerui::test
{
    namespace
    {
        constexpr UInt_32 Seeds = 12;
        constexpr auto Tolerance = static_cast<Float>(1e-4);

        [[nodiscard]] Float areaOf(const CityPlan::Area& area)
        {
            return x(area.size()) * y(area.size());
        }

        [[nodiscard]] bool overlap(const CityPlan::Area& a, const CityPlan::Area& b)
        {
            return allTrue(min(a.most, b.most) - max(a.least, b.least) > Float2(Tolerance));
        }

        [[nodiscard]] bool isInside(const CityPlan::Area& inner, const CityPlan::Area& outer)
        {
            return outer.inset(-Tolerance).contains(inner.least) && outer.inset(-Tolerance).contains(inner.most);
        }

        void assertApart(const std::vector<CityPlan::Area>& areas, const wchar_t* message)
        {
            for (auto i = Zero<ASizeT>(); i < areas.size(); ++i)
            {
                Assert::IsTrue(allTrue(areas[i].size() > Zero<Float2>()), message, LINE_INFO());
                for (auto j = i + One<ASizeT>(); j < areas.size(); ++j)
                {
                    Assert::IsFalse(overlap(areas[i], areas[j]), message, LINE_INFO());
                }
            }
        }
    }

    TEST_CLASS (CityPlanTest)
    {
        public
        :
        TEST_METHOD(streetsAndBlocksFillTheGround)
        {
            for (UInt_32 seed = 0; seed < Seeds; ++seed)
            {
                const auto plan = CityPlan::of(seed);
                auto parts = plan.blocks;
                std::ranges::transform(plan.streets, std::back_inserter(parts), &CityPlan::Street::area);
                assertApart(parts, L"streets and blocks");
                auto sum = Zero<Float>();
                for (const auto& part : parts)
                {
                    sum += areaOf(part);
                }
                const auto ground = sqr(Two<Float>() * CityPlan::HalfSize);
                Assert::AreEqual(ground, sum, static_cast<Float>(1e-4) * ground, L"the ground", LINE_INFO());
            }
        }

        TEST_METHOD(lotsAndParksLieApartWithinTheirBlocks)
        {
            for (UInt_32 seed = 0; seed < Seeds; ++seed)
            {
                const auto plan = CityPlan::of(seed);
                auto parts = plan.lots;
                parts.insert(parts.end(), plan.parks.begin(), plan.parks.end());
                assertApart(parts, L"lots and parks");
                for (const auto& part : parts)
                {
                    Assert::IsTrue(
                        std::ranges::any_of(
                            plan.blocks,
                            [&](const auto& block) { return isInside(part, block.inset(CityPlan::SidewalkWidth)); }
                        ),
                        L"within a block's sidewalk", LINE_INFO()
                    );
                }
            }
        }

        TEST_METHOD(treesStandApartInTheParks)
        {
            for (UInt_32 seed = 0; seed < Seeds; ++seed)
            {
                const auto& trees = CityPlan::of(seed).trees;
                const auto& parks = CityPlan::of(seed).parks;
                for (auto i = Zero<ASizeT>(); i < trees.size(); ++i)
                {
                    Assert::IsTrue(
                        std::ranges::any_of(
                            parks, [&](const auto& park)
                            { return park.inset(trees[i].radius - Tolerance).contains(trees[i].position); }
                        ),
                        L"in a park", LINE_INFO()
                    );
                    for (auto j = i + One<ASizeT>(); j < trees.size(); ++j)
                    {
                        Assert::IsTrue(
                            length(trees[i].position - trees[j].position)
                                >= trees[i].radius + trees[j].radius - Tolerance,
                            L"the distance", LINE_INFO()
                        );
                    }
                }
            }
        }

        // The lamps stand on the sidewalks, their light over the street
        TEST_METHOD(lampsStandBesideTheStreets)
        {
            for (UInt_32 seed = 0; seed < Seeds; ++seed)
            {
                const auto plan = CityPlan::of(seed);
                const auto onStreet = [&](const Float2& point)
                {
                    return std::ranges::any_of(
                        plan.streets, [&](const auto& street) { return street.area.contains(point); }
                    );
                };
                for (const auto& lamp : plan.lamps)
                {
                    Assert::IsFalse(onStreet(lamp.position), L"the pole", LINE_INFO());
                    Assert::IsTrue(
                        onStreet(lamp.position + static_cast<Float>(0.12) * lamp.towardsStreet), L"the light",
                        LINE_INFO()
                    );
                }
            }
        }
    };
}
