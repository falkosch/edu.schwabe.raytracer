#include "raytracing_tests.h"

#include "tree_kinds.h"

#include "raytracing/geometry/forms/tree/grow_tree.h"
#include "raytracing/geometry/forms/tree/tree_facets.h"

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <limits>
#include <string>
#include <vector>

namespace raytracer::test
{
    namespace
    {
        // A point's distance from the middle line of a stem, and the stem's radius where it is nearest
        [[nodiscard]] std::pair<Float, Float>
        distanceFrom(const TreeStems& stems, const ASizeT stem, const Float4& point)
        {
            auto nearest = std::numeric_limits<Float>::max();
            auto radius = Zero<Float>();
            for (auto ring = Zero<ASizeT>(); ring < stems.getSegments(); ++ring)
            {
                const auto at = stem + ring * stems.getStride();
                const auto from = stems.getPoints().one(at);
                const auto along = stems.getPoints().one(at + stems.getStride()) - from;
                const auto share = clamp(dot3(point - from, along) / dot3(along, along), Zero<Float>(), One<Float>());
                const auto distance = distance3(point, from + along * Float4(share));
                if (distance < nearest)
                {
                    nearest = distance;
                    radius = mix(stems.getRingRadii()[at], stems.getRingRadii()[at + stems.getStride()], share);
                }
            }
            return {nearest, radius};
        }

        [[nodiscard]] Float4 tipOf(const TreeStems& stems, const ASizeT stem)
        {
            return stems.getPoints().one(stem + stems.getSegments() * stems.getStride());
        }

        // FNV-1a over the bits of the numbers as floats
        [[nodiscard]] std::uint64_t checksum(const TreeSkeleton& skeleton)
        {
            auto sum = std::uint64_t{14695981039346656037u};
            const auto add = [&sum](const Float4& vector)
            {
                for (const auto component : {x(vector), y(vector), z(vector)})
                {
                    const auto value = static_cast<float>(component);
                    std::uint32_t bits{};
                    std::memcpy(&bits, &value, sizeof bits);
                    sum = (sum ^ bits) * 1099511628211u;
                }
            };
            for (const auto& level : skeleton.levels)
            {
                for (auto stem = Zero<ASizeT>(); stem < level.getCount(); ++stem)
                {
                    for (auto ring = Zero<ASizeT>(); ring <= level.getSegments(); ++ring)
                    {
                        add(level.getPoints().one(stem + ring * level.getStride()));
                        add(Float4(level.getRingRadii()[stem + ring * level.getStride()]));
                    }
                }
            }
            for (auto leaf = Zero<ASizeT>(); leaf < skeleton.leafCount; ++leaf)
            {
                add(skeleton.leafPoints.one(leaf));
                add(skeleton.leafDirections.one(leaf));
                add(skeleton.leafNormals.one(leaf));
            }
            return sum;
        }
    }

    TEST_CLASS(GrowTreeTest)
    {
        TEST_METHOD(branchesBeginWithinWhatCarriesThem)
        {
            constexpr auto tolerance = static_cast<Float>(2e-5);
            for (const auto& kind : treeKinds())
            {
                const auto skeleton = growTree(kind);
                Assert::AreEqual(kind.levels.size() + One<ASizeT>(), skeleton.levels.size(), L"levels", LINE_INFO());
                for (auto level = One<ASizeT>(); level < skeleton.levels.size(); ++level)
                {
                    const auto& on = skeleton.levels[level - One<ASizeT>()];
                    const auto& stems = skeleton.levels[level];
                    Assert::IsTrue(stems.getCount() > on.getCount(), L"branches", LINE_INFO());
                    // the circle within the facets of what carries it
                    const auto within = vectorization::cos(Pi<Float>() / static_cast<Float>(on.getSides()));
                    for (auto stem = Zero<ASizeT>(); stem < stems.getCount(); ++stem)
                    {
                        auto inside = false;
                        for (auto other = Zero<ASizeT>(); other < on.getCount() && !inside; ++other)
                        {
                            const auto [distance, radius] = distanceFrom(on, other, stems.getPoints().one(stem));
                            inside = distance < tolerance * kind.height
                                && stems.getRingRadii()[stem] <= radius * within + tolerance * kind.height;
                        }
                        Assert::IsTrue(inside, L"on one's middle line, no wider than it", LINE_INFO());
                    }
                }
            }
        }

        TEST_METHOD(directionsAndUpperSidesStandAcrossEachOther)
        {
            constexpr auto tolerance = static_cast<Float>(1e-4);
            for (const auto& kind : treeKinds())
            {
                const auto skeleton = growTree(kind);
                const auto check = [&](const Float4& direction, const Float4& upper)
                {
                    Assert::AreEqual(One<Float>(), length3(direction), tolerance, L"a direction", LINE_INFO());
                    Assert::AreEqual(One<Float>(), length3(upper), tolerance, L"an upper side", LINE_INFO());
                    Assert::AreEqual(Zero<Float>(), dot3(direction, upper), tolerance, L"across", LINE_INFO());
                };
                for (const auto& level : skeleton.levels)
                {
                    for (auto stem = Zero<ASizeT>(); stem < level.getCount(); ++stem)
                    {
                        for (auto ring = Zero<ASizeT>(); ring <= level.getSegments(); ++ring)
                        {
                            const auto at = stem + ring * level.getStride();
                            check(level.getDirections().one(at), level.getUppers().one(at));
                        }
                    }
                }
                for (auto leaf = Zero<ASizeT>(); leaf < skeleton.leafCount; ++leaf)
                {
                    check(skeleton.leafDirections.one(leaf), skeleton.leafNormals.one(leaf));
                }
            }
        }

        TEST_METHOD(aSeedGivesTheSameTreeWithEachCompiler)
        {
#ifndef VECTORIZATION_HIGH_PRECISION
            // the same with MSVC and clang-cl
            Assert::AreEqual(
                std::uint64_t{13999533748435988514u}, checksum(growTree(broadleaf())), L"checksum", LINE_INFO()
            );
#endif
            auto other = broadleaf();
            ++other.seed;
            Assert::IsTrue(checksum(growTree(broadleaf())) == checksum(growTree(broadleaf())), L"again", LINE_INFO());
            Assert::IsTrue(checksum(growTree(broadleaf())) != checksum(growTree(other)), L"another", LINE_INFO());
        }

        TEST_METHOD(aLevelsLengthLeavesTheRestAsItWas)
        {
            const auto before = growTree(broadleaf());
            auto longer = broadleaf();
            longer.levels[1].length *= Two<Float>();
            const auto after = growTree(longer);
            const auto& limbs = before.levels[1];
            Assert::AreEqual(limbs.getCount(), after.levels[1].getCount(), L"limbs", LINE_INFO());
            Assert::AreEqual(before.levels[2].getCount(), after.levels[2].getCount(), L"twigs", LINE_INFO());
            for (auto stem = Zero<ASizeT>(); stem < limbs.getCount(); ++stem)
            {
                Assert::IsTrue(allTrue(tipOf(limbs, stem) == tipOf(after.levels[1], stem)), L"a limb", LINE_INFO());
            }
            for (auto stem = Zero<ASizeT>(); stem < before.levels[2].getCount(); ++stem)
            {
                Assert::IsTrue(
                    allTrue(before.levels[2].getPoints().one(stem) == after.levels[2].getPoints().one(stem)),
                    L"where a twig begins", LINE_INFO()
                );
            }
        }

        TEST_METHOD(fallenLeavesLeaveTheOthersWhereTheyWere)
        {
            const auto summer = growTree(broadleaf());
            auto autumn = broadleaf();
            autumn.leaves.share = static_cast<Float>(0.3);
            const auto fewer = growTree(autumn);
            const auto share = static_cast<double>(fewer.leafCount) / static_cast<double>(summer.leafCount);
            Assert::AreEqual(0.3, share, 0.03, L"the share", LINE_INFO());
            auto at = Zero<ASizeT>();
            for (auto leaf = Zero<ASizeT>(); leaf < fewer.leafCount; ++leaf)
            {
                while (at < summer.leafCount
                    && !allTrue(summer.leafPoints.one(at) == fewer.leafPoints.one(leaf)))
                {
                    ++at;
                }
                Assert::IsTrue(at < summer.leafCount, L"one of the summer's, in their order", LINE_INFO());
            }
            autumn.leaves.share = Zero<Float>();
            Assert::AreEqual(Zero<ASizeT>(), growTree(autumn).leafCount, L"winter", LINE_INFO());
        }

        TEST_METHOD(aForkMakesTwoOfEachTrunk)
        {
            auto tree = broadleaf();
            for (const auto forks : {0u, 1u, 2u, 3u})
            {
                tree.forks = forks;
                for (const auto stems : {1u, 3u, 9u})
                {
                    tree.stems = stems;
                    const auto trunks = growTree(tree).levels.front();
                    Assert::AreEqual(static_cast<ASizeT>(stems << forks), trunks.getCount(), L"trunks", LINE_INFO());
                    for (auto stem = static_cast<ASizeT>(stems); stem < trunks.getCount(); ++stem)
                    {
                        // what a fork split off begins on the one before it, above the bare part, and has a tip of its
                        // own
                        const auto [distance, radius] = distanceFrom(
                            trunks, stem % (std::bit_floor(stem / stems) * stems), trunks.getPoints().one(stem)
                        );
                        Assert::IsTrue(distance < static_cast<Float>(1e-4), L"on its trunk", LINE_INFO());
                        Assert::IsTrue(trunks.getRingRadii()[stem] <= radius, L"no wider", LINE_INFO());
                        Assert::IsTrue(trunks.getStarts()[stem] >= tree.levels[0].bare, L"in the crown", LINE_INFO());
                        for (auto other = Zero<ASizeT>(); other < stem; ++other)
                        {
                            Assert::IsTrue(
                                distance3(tipOf(trunks, stem), tipOf(trunks, other)) > static_cast<Float>(0.05),
                                L"its own tip", LINE_INFO()
                            );
                        }
                    }
                }
            }
        }

        TEST_METHOD(bendsTowardsTheLightOrByItsWeight)
        {
            auto tree = broadleaf();
            tree.levels[0].wobble = tree.levels[0].angleVariation = Zero<Float>();
            for (const auto& [bend, up] : {std::pair{-1.0, -1.0}, {1.0, 1.0}})
            {
                tree.levels[0].bend = static_cast<Float>(bend);
                const auto limbs = growTree(tree).levels[1];
                for (auto stem = Zero<ASizeT>(); stem < limbs.getCount(); ++stem)
                {
                    const auto tip = stem + limbs.getSegments() * limbs.getStride();
                    Assert::AreEqual(
                        static_cast<Float>(up), y(limbs.getDirections().one(tip)), static_cast<Float>(1e-3), L"a tip",
                        LINE_INFO()
                    );
                }
            }
            // straight ones keep the angle to the trunk
            tree.levels[0].bend = Zero<Float>();
            tree.wobble = tree.bend = Zero<Float>();
            tree.forks = 0;
            tree.levels[0].angle = static_cast<Float>(90);
            tree.levels[0].tipAngle = static_cast<Float>(90);
            const auto limbs = growTree(tree).levels[1];
            for (auto stem = Zero<ASizeT>(); stem < limbs.getCount(); ++stem)
            {
                Assert::AreEqual(
                    y(limbs.getPoints().one(stem)), y(tipOf(limbs, stem)), static_cast<Float>(1e-4), L"level",
                    LINE_INFO()
                );
            }
        }

        TEST_METHOD(growsNoMoreThanTheMostFacets)
        {
            auto tree = broadleaf();
            constexpr ASizeT Most = 20000;
            Assert::IsFalse(growTree(tree).limited, L"all of it", LINE_INFO());
            for (const auto change : {0, 1, 2, 3, 4})
            {
                auto large = tree;
                (change == 0   ? large.stems
                 : change == 1 ? large.forks
                 : change == 2 ? large.levels[0].count
                 : change == 3 ? large.levels[1].count
                               : large.leaves.count) = std::numeric_limits<UInt_32>::max();
                const auto skeleton = growTree(large, Most);
                Assert::IsTrue(skeleton.limited, L"limited", LINE_INFO());
                const auto facets = treeFacets(skeleton, large.leaves.shape, large.leaves.width).indices.size();
                Assert::IsTrue(facets <= Most, L"no more", LINE_INFO());
                Assert::IsTrue(facets > Most / Two<ASizeT>(), L"what fits", LINE_INFO());
            }
        }
    };
}
