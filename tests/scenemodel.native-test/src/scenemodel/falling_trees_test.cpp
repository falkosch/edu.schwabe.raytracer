#include "scenemodel_tests.h"

#include <raytracing/geometry/partitioning/treebalancer/ObjectSAHKDTreeBalancer.h>
#include <raytracing/geometry/partitioning/treetraverser/WideKDTreeTraverser.h>
#include <scenemodel/falling_trees.h>
#include <scenemodel/tree_damage.h>

#include <cmath>

namespace scenemodel::test
{
    using raytracer::TreeFall;

    namespace
    {
        [[nodiscard]] Float number(const double value) noexcept
        {
            return static_cast<Float>(value);
        }

        // A conifer in a storm from the west: it falls towards +x
        [[nodiscard]] ObjectModel felledConifer()
        {
            ObjectModel object;
            object.form = treePreset(TreePreset::Conifer).form;
            object.form.tree.height = number(10);
            object.form.tree.trunkRadius = number(0.1);
            object.form.tree.condition.storm =
                {.speed = number(60), .direction = number(270), .yearsAgo = Two<Float>()};
            object.form.tree.condition.anchorage = One<Float>();
            return object;
        }

        // Ground of 60 by 60 that rises by that much per unit towards +x
        struct Slope
        {
            raytracer::LandscapeParameters landscape;
            std::unique_ptr<raytracer::Mesh> ground;
            raytracer::PlantGrid standing;

            explicit Slope(const double rise) : standing(Float2(number(60)), Two<ASizeT>())
            {
                landscape.size = Float2(number(60));
                raytracer::HeightGrid heights(landscape.size, 30);
                auto& points = heights.getHeights();
                for (auto row = Zero<ASizeT>(); row < heights.getRows(); ++row)
                {
                    for (auto column = Zero<ASizeT>(); column < heights.getColumns(); ++column)
                    {
                        const auto place = row * heights.getStride() + column;
                        points[place] = number(rise) * heights.getXs()[place];
                    }
                }
                ground = raytracer::Mesh::buildLandscapeMesh(
                    heights, One<Float>(),
                    std::make_unique<raytracer::WideKDTreeTraverser<raytracer::FacetIntersection>>(),
                    std::make_unique<raytracer::ObjectSAHKDTreeBalancer>()
                );
            }

            [[nodiscard]] FelledTree fell(const FallingTree& tree)
            {
                const auto felled = fellTrees(std::span(&tree, 1), *ground, landscape, standing);
                Assert::AreEqual(One<ASizeT>(), felled.size(), L"one", LINE_INFO());
                return felled.front();
            }
        };
    }

    TEST_CLASS (FallingTreesTest)
    {
        public
        :
        TEST_METHOD(onlyWhatAStormFellsFalls)
        {
            auto object = felledConifer();
            const auto here = Identity<MFloat4x4>();
            const auto falling = fallingTree(object, 4, here);
            Assert::IsTrue(falling.has_value(), L"it falls", LINE_INFO());
            Assert::AreEqual(ASizeT{4}, falling->object, L"which", LINE_INFO());
            Assert::AreEqual(number(10), falling->length, number(1e-4), L"its length", LINE_INFO());
            Assert::AreEqual(Zero<Float>(), falling->direction, number(1e-3), L"to the east", LINE_INFO());
            Assert::AreEqual(number(0.47), falling->pit.radius, number(1e-3), L"its pit", LINE_INFO());
            Assert::IsTrue(
                falling->pit.bare > Half<Float>() && falling->pit.bare < One<Float>(), L"earth", LINE_INFO()
            );
            // one that breaks leaves none
            object.form.tree.condition.anchorage = number(1e6);
            Assert::AreEqual(Zero<Float>(), fallingTree(object, 4, here)->pit.radius, L"no pit", LINE_INFO());
            object.form.tree.condition.storm = {};
            Assert::IsFalse(fallingTree(object, 4, here).has_value(), L"it stands", LINE_INFO());
        }

        TEST_METHOD(liesAlongTheSlopeWhateverItsTurn)
        {
            Slope hill(0.3);
            const auto tree = *fallingTree(felledConifer(), 0, Identity<MFloat4x4>());
            const auto felled = hill.fell(tree);
            Assert::IsTrue(felled.place.has_value(), L"it lies", LINE_INFO());
            const auto expected = number(std::atan(0.3) * 180 / 3.14159265358979);
            Assert::AreEqual(expected, felled.place->slope, number(0.1), L"up the hill", LINE_INFO());
            const auto object = felledConifer();
            const auto level = treeDamage(object.form.tree, TreeChances{});
            const auto own = onGround(level, felled, object.form.tree.condition, Identity<MFloat4x4>());
            Assert::AreEqual(expected, own.groundSlope, number(0.1), L"its slope", LINE_INFO());
            Assert::AreEqual(Zero<Float>(), own.direction, number(1e-3), L"its way", LINE_INFO());
            Assert::IsTrue(own.fall == level.fall && own.decay == level.decay, L"the rest", LINE_INFO());
            // in a space that is turned by a quarter against the landscape's: its +x is the landscape's +z
            const auto turned = MFloat4x4(
                Float4(0, 0, 1, 0), Float4(0, 1, 0, 0), Float4(-1, 0, 0, 0), Float4(0, 0, 0, 1)
            );
            const auto other = onGround(level, felled, object.form.tree.condition, turned);
            Assert::AreEqual(number(90), std::abs(other.direction), number(1e-3), L"across", LINE_INFO());
            Assert::AreEqual(expected, other.groundSlope, number(0.1), L"as steep", LINE_INFO());
        }

        TEST_METHOD(fallsBesideWhatStandsOrIsHeldByIt)
        {
            Slope level(0);
            const auto tree = *fallingTree(felledConifer(), 0, Identity<MFloat4x4>());
            level.standing.add(number(5), Zero<Float>());
            const auto beside = level.fell(tree);
            Assert::IsTrue(beside.place && std::abs(beside.place->direction) > One<Float>(), L"beside", LINE_INFO());
            Assert::AreEqual(beside.place->direction, beside.tree.pit.direction, L"its pit too", LINE_INFO());

            Slope thick(0);
            for (auto z = -6.0; z <= 6.0; z += 0.25)
            {
                thick.standing.add(number(5), number(z));
            }
            const auto held = thick.fell(tree);
            Assert::IsFalse(held.place.has_value(), L"no way", LINE_INFO());
            const auto object = felledConifer();
            const auto damage = onGround(
                treeDamage(object.form.tree, TreeChances{}), held, object.form.tree.condition, Identity<MFloat4x4>()
            );
            Assert::IsTrue(damage.fall == TreeFall::Standing && damage.decay == Zero<Float>(), L"it lives",
                           LINE_INFO());
            Assert::IsTrue(damage.tornBranches > Zero<Float>(), L"it lost branches", LINE_INFO());
        }

        TEST_METHOD(fallsOverTheLandscapesEdge)
        {
            Slope hill(0.3);
            auto tree = *fallingTree(felledConifer(), 0, Identity<MFloat4x4>());
            tree.pit.foot = Float2(number(25), Zero<Float>());
            const auto half = hill.fell(tree);
            Assert::IsTrue(half.place && half.place->slope > number(5), L"by what carries it", LINE_INFO());
            tree.pit.foot = Float2(number(29.5), Zero<Float>());
            const auto outside = hill.fell(tree);
            Assert::IsTrue(outside.place && outside.place->slope == Zero<Float>(), L"nothing carries it", LINE_INFO());
        }

        TEST_METHOD(itsOwnClearingDoesNotHoldIt)
        {
            Slope level(0);
            raytracer::LevelClearing around;
            around.outline = {Float2(number(-2)), Float2(Two<Float>(), number(-2)), Float2(Two<Float>()),
                              Float2(number(-2), Two<Float>())};
            raytracer::LevelClearing house;
            house.outline = {Float2(number(4), number(-9)), Float2(number(7), number(-9)), Float2(number(7), number(9)),
                             Float2(number(4), number(9))};
            level.landscape.clearings = {around};
            const auto tree = *fallingTree(felledConifer(), 0, Identity<MFloat4x4>());
            Assert::IsTrue(level.fell(tree).place.has_value(), L"over its edge", LINE_INFO());
            level.landscape.clearings.push_back(house);
            Assert::IsFalse(level.fell(tree).place.has_value(), L"not into another", LINE_INFO());
        }
    };
}
