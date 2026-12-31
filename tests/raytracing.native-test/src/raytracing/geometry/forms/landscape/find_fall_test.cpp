#include "raytracing_tests.h"

#include "raytracing/geometry/forms/landscape/HeightGrid.h"
#include "raytracing/geometry/forms/landscape/find_fall.h"
#include "raytracing/geometry/forms/landscape/ground_at.h"
#include "raytracing/geometry/partitioning/treebalancer/ObjectSAHKDTreeBalancer.h"
#include "raytracing/geometry/partitioning/treetraverser/WideKDTreeTraverser.h"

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

        // A plane of 40 by 40 that rises along x
        [[nodiscard]] std::unique_ptr<Mesh> slope(const double rise)
        {
            HeightGrid ground(Float2(number(40)), 32);
            for (auto at = Zero<ASizeT>(); at < ground.getHeights().size(); ++at)
            {
                ground.getHeights()[at] = number(rise) * ground.getXs()[at];
            }
            return Mesh::buildLandscapeMesh(
                ground, One<Float>(), std::make_unique<WideKDTreeTraverser<FacetIntersection>>(),
                std::make_unique<ObjectSAHKDTreeBalancer>()
            );
        }

        // A tree of 10 at the foot that the wind pushes towards +x, up to 30 degrees off
        [[nodiscard]] std::optional<FallPlace> fall(
            const Mesh& ground, const Float4& foot, const std::vector<LevelClearing>& clearings,
            const PlantGrid& standing, const double direction = 0.0
        )
        {
            return findFall(
                ground, Float2(number(40)), clearings, standing, foot, number(10), One<Float>(), Half<Float>(),
                number(direction), number(30)
            );
        }
    }

    TEST_CLASS(FindFallTest)
    {
        TEST_METHOD(theGroundIsAsHighAndAsLevelAsItsMesh)
        {
            const auto ground = slope(0.5);
            const auto under = groundAt(*ground, number(3), number(-4));
            Assert::IsTrue(under.has_value(), L"ground", LINE_INFO());
            Assert::AreEqual(number(1.5), under->first, number(1e-4), L"its height", LINE_INFO());
            Assert::AreEqual(number(1.0 / std::sqrt(1.25)), under->second, number(1e-3), L"how level", LINE_INFO());
            Assert::IsFalse(groundAt(*ground, number(21), Zero<Float>()).has_value(), L"past its edge", LINE_INFO());
        }

        TEST_METHOD(aTreeFallsWithTheWindAlongTheGround)
        {
            const PlantGrid nothing(Float2(number(40)), 16);
            for (const auto rise : {-0.4, 0.0, 0.3})
            {
                const auto ground = slope(rise);
                const auto place = fall(*ground, OneW<Float4>(), {}, nothing);
                Assert::IsTrue(place.has_value(), L"it falls", LINE_INFO());
                Assert::AreEqual(Zero<Float>(), place->direction, number(1e-4), L"with the wind", LINE_INFO());
                Assert::AreEqual(
                    number(std::atan(rise) * 180.0 / 3.14159265358979), place->slope, number(0.05), L"as the ground",
                    LINE_INFO()
                );
                const auto across = fall(*ground, OneW<Float4>(), {}, nothing, 90.0);
                Assert::IsTrue(across.has_value(), L"across", LINE_INFO());
                Assert::AreEqual(Zero<Float>(), across->slope, number(0.05), L"level", LINE_INFO());
            }
            // too steep to stay
            Assert::IsFalse(fall(*slope(1.5), OneW<Float4>(), {}, nothing).has_value(), L"a wall", LINE_INFO());
        }

        TEST_METHOD(aTreeFallsBesideWhatStandsInItsWay)
        {
            const auto ground = slope(0.0);
            PlantGrid standing(Float2(number(40)), 16);
            standing.add(number(6), number(0.1));
            const auto place = fall(*ground, OneW<Float4>(), {}, standing);
            Assert::IsTrue(place.has_value(), L"it falls", LINE_INFO());
            Assert::IsTrue(
                std::abs(place->direction) > number(3) && std::abs(place->direction) <= number(30), L"past it",
                LINE_INFO()
            );
            const auto angle = place->direction * Pi<Float>() / number(180);
            Assert::IsTrue(
                std::abs(number(6) * vectorization::sin(angle) - number(0.1) * vectorization::cos(angle))
                    >= number(0.45), L"as far from it", LINE_INFO()
            );
            // what stands at its own foot, itself among it, doesn't hold it
            PlantGrid own(Float2(number(40)), 16);
            own.add(Zero<Float>(), Zero<Float>());
            Assert::IsTrue(fall(*ground, OneW<Float4>(), {}, own).has_value(), L"itself", LINE_INFO());
            // a row of trunks does
            for (auto step = -20; step <= 20; ++step)
            {
                standing.add(number(5), number(0.4 * step));
            }
            Assert::IsFalse(fall(*ground, OneW<Float4>(), {}, standing).has_value(), L"a fence", LINE_INFO());
        }

        TEST_METHOD(noTreeFallsIntoAClearingOrOverTheEdge)
        {
            const auto ground = slope(0.0);
            const PlantGrid nothing(Float2(number(40)), 16);
            LevelClearing house;
            for (const auto& [px, pz] : {std::pair{4.0, 1.0}, {12.0, 1.0}, {12.0, 12.0}, {4.0, 12.0}})
            {
                house.outline.emplace_back(number(px), number(pz));
            }
            house.margin = Half<Float>();
            const auto place = fall(*ground, OneW<Float4>(), {house}, nothing);
            Assert::IsTrue(place.has_value() && place->direction < Zero<Float>(), L"away from it", LINE_INFO());
            // its crown stays out of it
            Assert::IsFalse(
                fall(*ground, Float4(Zero<Float>(), Zero<Float>(), number(6), One<Float>()), {house}, nothing)
                    .has_value(), L"towards it", LINE_INFO()
            );
            Assert::IsFalse(
                fall(*ground, Float4(number(15), Zero<Float>(), Zero<Float>(), One<Float>()), {}, nothing).has_value(),
                L"over the edge", LINE_INFO()
            );
        }
    };
}
