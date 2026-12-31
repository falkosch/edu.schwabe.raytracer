#include "scenemodel_tests.h"

#include <scenemodel/tree_damage.h>
#include <scenemodel/tree_presets.h>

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

        // A pine of 15 m
        [[nodiscard]] TreeModel pine()
        {
            auto tree = treePreset(TreePreset::Conifer).form.tree;
            tree.height = number(15);
            tree.trunkRadius = number(0.15);
            return tree;
        }
    }

    TEST_CLASS (TreeDamageTest)
    {
        public
        :
        TEST_METHOD(aTreeInItsPrimeHasNone)
        {
            Assert::IsTrue(treeDamage(pine(), TreeChances{}).isNone(), L"none", LINE_INFO());
            auto tree = pine();
            tree.condition.storm.speed = number(5);
            Assert::IsTrue(treeDamage(tree, TreeChances{}).isNone(), L"a breeze", LINE_INFO());
        }

        TEST_METHOD(woodRotsSlowlyThenFasterThenSlowly)
        {
            TreeConditionModel condition;
            condition.yearsToRot = number(60);
            Assert::AreEqual(Zero<Float>(), decayAfter(condition, Zero<Float>()), L"alive", LINE_INFO());
            Assert::AreEqual(Zero<Float>(), decayAfter(condition, number(-5)), L"before", LINE_INFO());
            Assert::AreEqual(Half<Float>(), decayAfter(condition, number(30)), number(1e-6), L"half", LINE_INFO());
            Assert::AreEqual(number(0.104), decayAfter(condition, number(12)), number(1e-6), L"a fifth", LINE_INFO());
            Assert::AreEqual(One<Float>(), decayAfter(condition, number(60)), L"gone", LINE_INFO());
            Assert::AreEqual(One<Float>(), decayAfter(condition, number(1e6)), L"long gone", LINE_INFO());
            condition.yearsToRot = Zero<Float>();
            Assert::AreEqual(One<Float>(), decayAfter(condition, One<Float>()), L"at once", LINE_INFO());
            Assert::AreEqual(Zero<Float>(), decayAfter(condition, Zero<Float>()), L"but not alive", LINE_INFO());
        }

        TEST_METHOD(theWindThatFellsATreeFollowsFromItsShapeAndItsGround)
        {
            const auto usual = criticalWinds(pine());
            // by hand: 400 * 1.85 * pi / 4 * 0.45 = 261.5 kg per d^2 h, times 140 over 111.7
            Assert::AreEqual(number(18.1), usual.uproots, number(0.1), L"uproots", LINE_INFO());
            // sqrt(40e6 * pi / (32 * 111.7) * d / h), d = 0.3 * (1 - 1.3 / 15)
            Assert::AreEqual(
                number(std::sqrt(40e6 * 3.14159265358979 / (32.0 * 111.7) * 0.3 * (1.0 - 1.3 / 15.0) / 15.0)),
                usual.snaps, number(0.01), L"snaps", LINE_INFO()
            );
            auto tree = pine();
            tree.condition.anchorage *= number(4);
            Assert::AreEqual(
                Two<Float>() * usual.uproots, criticalWinds(tree).uproots, number(1e-3), L"deep ground", LINE_INFO()
            );
            Assert::AreEqual(usual.snaps, criticalWinds(tree).snaps, L"the same trunk", LINE_INFO());
            tree = pine();
            tree.condition.strength *= number(4);
            Assert::AreEqual(
                Two<Float>() * usual.snaps, criticalWinds(tree).snaps, number(1e-3), L"strong wood", LINE_INFO()
            );
            // the same tree in other units
            tree = pine();
            tree.height *= number(0.1);
            tree.trunkRadius *= number(0.1);
            Assert::AreEqual(usual.uproots, criticalWinds(tree).uproots, number(1e-3), L"any size", LINE_INFO());
            // rot weakens both, but a bare crown takes less wind
            Assert::IsTrue(criticalWinds(pine(), number(0.45)).snaps < criticalWinds(pine(), number(0.15)).snaps,
                           L"rotten", LINE_INFO());
            Assert::IsTrue(criticalWinds(pine(), number(0.11)).snaps > usual.snaps, L"bare", LINE_INFO());
        }

        TEST_METHOD(aStormTearsTheTreeOutOrBreaksIt)
        {
            auto tree = pine();
            auto& condition = tree.condition;
            condition.storm = {.speed = number(25), .direction = number(300), .yearsAgo = number(8)};
            const auto uprooted = treeDamage(tree, TreeChances{});
            Assert::IsTrue(uprooted.fall == TreeFall::Uprooted, L"uprooted", LINE_INFO());
            Assert::AreEqual(number(30), uprooted.direction, number(1e-4), L"downwind", LINE_INFO());
            Assert::AreEqual(decayAfter(condition, number(8)), uprooted.decay, L"rotting since", LINE_INFO());
            Assert::AreEqual(number(0.705), uprooted.rootRadius, number(1e-3), L"its plate", LINE_INFO());
            Assert::AreEqual(number(0.33), uprooted.rootDepth, number(1e-3), L"its depth", LINE_INFO());
            Assert::IsTrue(uprooted.tornBranches > Zero<Float>(), L"branches", LINE_INFO());

            condition.anchorage = number(1000);
            Assert::IsTrue(treeDamage(tree, TreeChances{}).fall == TreeFall::Standing, L"it held", LINE_INFO());
            Assert::AreEqual(Zero<Float>(), treeDamage(tree, TreeChances{}).decay, L"and lives", LINE_INFO());
            condition.storm.speed = number(40);
            const auto snapped = treeDamage(tree, TreeChances{});
            Assert::IsTrue(snapped.fall == TreeFall::Snapped, L"snapped", LINE_INFO());
            Assert::IsTrue(snapped.breakHeight >= number(0.1) && snapped.breakHeight <= Half<Float>(), L"where",
                           LINE_INFO());

            // what was a pole already when the storm came stands or fell by itself
            condition.yearsDead = number(38);
            const auto pole = treeDamage(tree, TreeChances{});
            Assert::IsTrue(pole.fall == TreeFall::Standing, L"a pole", LINE_INFO());
            Assert::AreEqual(decayAfter(condition, number(38)), pole.decay, L"dead before", LINE_INFO());
        }

        TEST_METHOD(chancesVaryAroundTheKind)
        {
            const auto one = TreeChances::of(7);
            const auto again = TreeChances::of(7);
            Assert::IsTrue(one.hold == again.hold && one.strength == again.strength && one.wind == again.wind,
                           L"the same", LINE_INFO());
            auto snapped = 0;
            auto uprooted = 0;
            auto tree = pine();
            tree.condition.storm.speed = number(20);
            for (UInt_32 seed = 0; seed < 2000; ++seed)
            {
                const auto chances = TreeChances::of(seed);
                Assert::IsTrue(chances.hold >= number(0.59) && chances.hold <= number(4.03), L"hold", LINE_INFO());
                Assert::IsTrue(
                    chances.strength >= number(0.19) && chances.strength <= number(1.16), L"strength", LINE_INFO()
                );
                Assert::IsTrue(chances.wind >= number(0.84) && chances.wind <= number(1.16), L"wind", LINE_INFO());
                const auto fall = treeDamage(tree, chances).fall;
                snapped += fall == TreeFall::Snapped ? 1 : 0;
                uprooted += fall == TreeFall::Uprooted ? 1 : 0;
            }
            // some of the wood stands, and of what fell the smaller part broke
            Assert::IsTrue(snapped > 100 && uprooted > snapped && snapped + uprooted < 1700, L"both", LINE_INFO());
        }

        TEST_METHOD(droughtDriesAsMuchOfTheCrown)
        {
            auto tree = pine();
            tree.condition.drought = number(0.2);
            Assert::AreEqual(number(0.2), treeDamage(tree, TreeChances{}).dried, L"a share", LINE_INFO());
            tree.condition.drought = Two<Float>();
            Assert::AreEqual(One<Float>(), treeDamage(tree, TreeChances{}).dried, L"all of it", LINE_INFO());
            tree.branches.clear();
            Assert::IsTrue(treeDamage(tree, TreeChances{}).isNone(), L"no crown", LINE_INFO());
        }

        TEST_METHOD(mossGrowsOverDeadWood)
        {
            TreeConditionModel condition;
            condition.mossYears = number(30);
            Assert::AreEqual(Zero<Float>(), mossAfter(condition, Zero<Float>()), L"fresh", LINE_INFO());
            Assert::AreEqual(Half<Float>(), mossAfter(condition, number(15)), number(1e-5), L"half", LINE_INFO());
            Assert::AreEqual(One<Float>(), mossAfter(condition, number(90)), L"all", LINE_INFO());
            condition.mossYears = Zero<Float>();
            Assert::AreEqual(Zero<Float>(), mossAfter(condition, number(90)), L"dry", LINE_INFO());
            // since its death, or since the storm that felled it
            condition.storm.yearsAgo = number(12);
            condition.yearsDead = number(5);
            raytracer::TreeDamage damage;
            Assert::AreEqual(number(5), yearsDead(condition, damage), L"standing", LINE_INFO());
            damage.fall = TreeFall::Uprooted;
            Assert::AreEqual(number(12), yearsDead(condition, damage), L"felled", LINE_INFO());
        }

        TEST_METHOD(anUprootedTreeLeavesItsPlatesPit)
        {
            TreeConditionModel condition;
            raytracer::TreeDamage damage;
            damage.rootRadius = Half<Float>();
            damage.rootDepth = number(0.25);
            const auto fresh = groundPit(damage, condition, Float2(One<Float>()), Two<Float>(), number(40));
            Assert::AreEqual(One<Float>(), fresh.radius, L"as large", LINE_INFO());
            Assert::AreEqual(Half<Float>(), fresh.depth, L"as deep", LINE_INFO());
            Assert::AreEqual(Zero<Float>(), fresh.crumbled, L"whole", LINE_INFO());
            Assert::AreEqual(One<Float>(), fresh.bare, L"all earth", LINE_INFO());
            damage.decay = One<Float>();
            condition.storm.yearsAgo = number(20);
            const auto old = groundPit(damage, condition, Float2(One<Float>()), Two<Float>(), number(40));
            Assert::AreEqual(number(0.65), old.crumbled, number(1e-5), L"crumbled", LINE_INFO());
            Assert::AreEqual(Zero<Float>(), old.bare, L"overgrown", LINE_INFO());
        }

        TEST_METHOD(valuesOutOfRangeAreTakenAsFarAsTheyGo)
        {
            auto tree = pine();
            tree.condition.shade = number(3);
            Assert::AreEqual(One<Float>(), treeDamage(tree, TreeChances{}).shaded, L"all of it", LINE_INFO());
            tree.condition.anchorage = number(-1);
            tree.condition.strength = number(-1);
            tree.condition.storm.speed = number(1e6);
            tree.height = tree.trunkRadius = Zero<Float>();
            const auto damage = treeDamage(tree, TreeChances{});
            Assert::IsTrue(damage.tornBranches <= One<Float>(), L"all branches", LINE_INFO());
            Assert::IsTrue(std::isfinite(damage.decay) && std::isfinite(damage.breakHeight), L"numbers", LINE_INFO());
        }
    };
}
