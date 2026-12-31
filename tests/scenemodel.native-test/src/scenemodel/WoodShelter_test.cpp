#include "scenemodel_tests.h"

#include <scenemodel/WoodShelter.h>

#include <algorithm>
#include <cmath>

namespace scenemodel::test
{
    namespace
    {
        [[nodiscard]] Float number(const double value) noexcept
        {
            return static_cast<Float>(value);
        }

        // The factor as the package fgr has it, by hand
        [[nodiscard]] double expectedFactor(double spacing, const double toEdge, const double gap)
        {
            spacing = std::clamp(spacing, 0.075, 0.45);
            const auto base = 1.1127 * spacing + 0.0311;
            const auto edge = 0.9701 - 1.273 * spacing;
            const auto deep = 2.7193 * spacing - 0.061 + edge * std::pow(base, 9);
            const auto open = std::pow(std::min(gap, 10.0) / 10, 0.3467);
            return (deep + edge * (std::pow(base, std::min(toEdge, 9.0)) - std::pow(base, 9)) * open) / deep;
        }

        // Trees of 16 every 4 in rows across the wind from the west (along z), on level land of 324 x 324, but for a
        // gap from x = -40 to 40
        [[nodiscard]] std::vector<WoodShelter::Tree> rows()
        {
            std::vector<WoodShelter::Tree> trees;
            for (auto column = -40; column <= 40; ++column)
            {
                for (auto row = -10; row <= 10; ++row)
                {
                    if (std::abs(column) >= 10)
                    {
                        trees.push_back({Float2(number(4 * column), number(4 * row)), number(16)});
                    }
                }
            }
            return trees;
        }

        [[nodiscard]] ASizeT treeAt(const std::vector<WoodShelter::Tree>& trees, const double atX, const double atZ)
        {
            const auto found = std::ranges::find_if(trees, [&](const WoodShelter::Tree& tree)
            {
                return x(tree.foot) == number(atX) && y(tree.foot) == number(atZ);
            });
            Assert::IsTrue(found != trees.end(), L"a tree there", LINE_INFO());
            return static_cast<ASizeT>(found - trees.begin());
        }

        constexpr auto West = static_cast<Float>(270);
    }

    TEST_CLASS (WoodShelterTest)
    {
        public
        :
        TEST_METHOD(theFactorIsThatOfForestGales)
        {
            for (const auto spacing : {0.05, 0.1, 0.25, 0.4, 0.6})
            {
                for (const auto toEdge : {0.0, 0.5, 1.0, 3.0, 12.0})
                {
                    for (const auto gap : {0.0, 0.4, 2.0, 10.0, 40.0})
                    {
                        const auto expected = expectedFactor(spacing, toEdge, gap);
                        Assert::AreEqual(
                            expected, static_cast<double>(edgeGapFactor(number(spacing), number(toEdge), number(gap))),
                            1e-4 * expected, L"the factor", LINE_INFO()
                        );
                    }
                }
            }
            Assert::AreEqual(One<Float>(), edgeGapFactor(number(0.3), number(9), number(10)), number(1e-6),
                             L"deep within", LINE_INFO());
        }

        TEST_METHOD(treesBehindAGapGetMoreWind)
        {
            const auto trees = rows();
            const WoodShelter shelter(trees, Float2(number(324)), West);
            // the gap of 80 is 5 heights wide; the trees stand 4 apart
            const auto atGap = shelter.windAt(treeAt(trees, 40, 0));
            const auto expected = std::sqrt(expectedFactor(4.0 / 16, 0, 76.0 / 16));
            Assert::AreEqual(expected, static_cast<double>(atGap), 0.12, L"at its edge", LINE_INFO());
            auto before = atGap;
            for (const auto within : {48.0, 60.0, 80.0})
            {
                const auto here = shelter.windAt(treeAt(trees, within, 0));
                Assert::IsTrue(here < before && here >= One<Float>(), L"less behind it", LINE_INFO());
                before = here;
            }
            Assert::AreEqual(One<Float>(), shelter.windAt(treeAt(trees, -40, 0)), number(1e-3),
                             L"before it, the wood shelters", LINE_INFO());
            Assert::AreEqual(One<Float>(), shelter.windAt(treeAt(trees, -160, 0)), L"the wood goes on beyond the land",
                             LINE_INFO());
            // from the east it is the other side
            const WoodShelter eastern(trees, Float2(number(324)), static_cast<Float>(90));
            Assert::AreEqual(One<Float>(), eastern.windAt(treeAt(trees, 40, 0)), number(1e-3), L"sheltered now",
                             LINE_INFO());
            Assert::AreEqual(atGap, eastern.windAt(treeAt(trees, -40, 0)), number(1e-3), L"as windy", LINE_INFO());
        }

        TEST_METHOD(whatFellSheltersNoMore)
        {
            const auto trees = rows();
            WoodShelter shelter(trees, Float2(number(324)), West);
            const auto behind = treeAt(trees, 120, 0);
            Assert::AreEqual(One<Float>(), shelter.windAt(behind), number(3e-3), L"deep within", LINE_INFO());
            for (auto atX = 104.0; atX < 120; atX += 4)
            {
                shelter.remove(treeAt(trees, atX, 0));
            }
            Assert::IsTrue(shelter.windAt(behind) > number(1.15), L"a gap of four trees", LINE_INFO());
        }

        TEST_METHOD(theWindMeetsTheFirstTreesFirst)
        {
            const auto trees = rows();
            const WoodShelter shelter(trees, Float2(number(324)), West);
            const auto order = shelter.upwindFirst();
            Assert::AreEqual(trees.size(), order.size(), L"each once", LINE_INFO());
            for (auto index = One<ASizeT>(); index < order.size(); ++index)
            {
                Assert::IsTrue(
                    x(trees[order[index - 1]].foot) <= x(trees[order[index]].foot) + number(1e-3), L"from the west",
                    LINE_INFO()
                );
            }
            // smaller plants, and none
            const std::vector<WoodShelter::Tree> none;
            Assert::IsTrue(WoodShelter(none, Float2(number(10)), West).upwindFirst().empty(), L"none", LINE_INFO());
        }
    };
}
