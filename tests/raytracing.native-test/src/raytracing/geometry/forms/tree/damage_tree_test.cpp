#include "raytracing_tests.h"

#include "tree_kinds.h"

#include "raytracing/geometry/forms/meshes/Mesh.h"
#include "raytracing/geometry/forms/tree/damage_tree.h"
#include "raytracing/geometry/forms/tree/grow_tree.h"
#include "raytracing/geometry/forms/tree/tree_facets.h"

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

        [[nodiscard]] Float4 baseOf(const TreeStems& stems, const ASizeT stem)
        {
            return stems.getPoints().one(stem);
        }

        [[nodiscard]] Float4 tipOf(const TreeStems& stems, const ASizeT stem)
        {
            return stems.getPoints().one(stem + stems.getSegments() * stems.getStride());
        }

        [[nodiscard]] TreeDamage decayed(const double decay)
        {
            TreeDamage damage;
            damage.decay = number(decay);
            return damage;
        }

        [[nodiscard]] TreeDamage felled(const TreeFall fall)
        {
            TreeDamage damage;
            damage.fall = fall;
            damage.breakHeight = number(0.25);
            damage.rootRadius = number(0.9);
            return damage;
        }

        // One straight trunk with whorls of branches and needles on their twigs
        [[nodiscard]] TreeParameters conifer()
        {
            auto tree = treeKinds()[1];
            tree.stems = 1;
            tree.forks = 0;
            return tree;
        }

        // Each stem begins on the middle line of what carries it by its number
        void checkCarriers(const TreeSkeleton& tree, const Float tolerance)
        {
            for (auto level = One<ASizeT>(); level < tree.levels.size(); ++level)
            {
                const auto& stems = tree.levels[level];
                const auto& on = tree.levels[level - One<ASizeT>()];
                for (auto stem = Zero<ASizeT>(); stem < stems.getCount(); ++stem)
                {
                    const auto carrier = tree.carriers[level].stems[stem];
                    Assert::IsTrue(carrier >= 0 && static_cast<ASizeT>(carrier) < on.getCount(), L"one", LINE_INFO());
                    auto nearest = std::numeric_limits<Float>::max();
                    for (auto ring = Zero<ASizeT>(); ring < on.getSegments(); ++ring)
                    {
                        const auto at = static_cast<ASizeT>(carrier) + ring * on.getStride();
                        const auto from = on.getPoints().one(at);
                        const auto along = on.getPoints().one(at + on.getStride()) - from;
                        const auto length = dot3(along, along);
                        const auto share = length > Zero<Float>()
                            ? clamp(dot3(baseOf(stems, stem) - from, along) / length, Zero<Float>(), One<Float>())
                            : Zero<Float>();
                        nearest = min(nearest, distance3(baseOf(stems, stem), from + along * Float4(share)));
                    }
                    Assert::IsTrue(nearest < tolerance, L"on it", LINE_INFO());
                }
            }
        }
    }

    TEST_CLASS(DamageTreeTest)
    {
        TEST_METHOD(noDamageLeavesTheTreeAsItGrew)
        {
            Assert::IsTrue(TreeDamage{}.isNone(), L"none", LINE_INFO());
            const auto grown = growTree(broadleaf());
            const auto left = damageTree(grown, TreeDamage{});
            Assert::AreEqual(grown.leafCount, left.leafCount, L"leaves", LINE_INFO());
            Assert::AreEqual(Zero<ASizeT>(), left.deadLeafCount, L"alive", LINE_INFO());
            for (auto level = Zero<ASizeT>(); level < grown.levels.size(); ++level)
            {
                Assert::AreEqual(
                    grown.levels[level].getCount(), left.levels[level].getCount(), L"stems", LINE_INFO()
                );
            }
        }

        TEST_METHOD(whatStaysWholeStaysWhereItGrew)
        {
            // so little damage that all stems are whole: the same bits
            const auto grown = growTree(broadleaf());
            const auto left = damageTree(grown, decayed(0.01));
            Assert::AreEqual(left.leafCount, left.deadLeafCount, L"dead", LINE_INFO());
            Assert::AreEqual(grown.leafCount, left.leafCount, L"withered leaves", LINE_INFO());
            for (auto level = Zero<ASizeT>(); level < grown.levels.size(); ++level)
            {
                const auto& before = grown.levels[level];
                const auto& after = left.levels[level];
                Assert::AreEqual(before.getCount(), after.getCount(), L"stems", LINE_INFO());
                for (auto stem = Zero<ASizeT>(); stem < before.getCount(); ++stem)
                {
                    for (auto ring = Zero<ASizeT>(); ring <= before.getSegments(); ++ring)
                    {
                        const auto at = stem + ring * before.getStride();
                        Assert::IsTrue(
                            allTrue(before.getPoints().one(at) == after.getPoints().one(at))
                            && before.getRingRadii()[at] == after.getRingRadii()[at], L"a ring", LINE_INFO()
                        );
                    }
                    Assert::IsTrue(before.getBase(stem) == after.getBase(stem), L"a base", LINE_INFO());
                    Assert::IsFalse(after.isBroken(stem), L"unbroken", LINE_INFO());
                }
            }
        }

        TEST_METHOD(decayTakesTheLeavesThenTheTwigsTheBranchesAndTheTrunk)
        {
            for (const auto& kind : {broadleaf(), conifer()})
            {
                const auto grown = growTree(kind);
                auto leaves = grown.leafCount;
                std::vector<ASizeT> counts;
                for (const auto& level : grown.levels)
                {
                    counts.push_back(level.getCount());
                }
                auto top = kind.height * Two<Float>();
                for (const auto decay :
                     {0.02, 0.05, 0.08, 0.1, 0.15, 0.2, 0.3, 0.4, 0.5, 0.55, 0.6, 0.65, 0.7, 0.9, 1.0})
                {
                    const auto left = damageTree(grown, decayed(decay));
                    Assert::IsTrue(left.leafCount <= leaves, L"no leaf comes back", LINE_INFO());
                    leaves = left.leafCount;
                    for (auto level = Zero<ASizeT>(); level < counts.size(); ++level)
                    {
                        Assert::IsTrue(left.levels[level].getCount() <= counts[level], L"no branch", LINE_INFO());
                        counts[level] = left.levels[level].getCount();
                    }
                    auto highest = Zero<Float>();
                    for (auto stem = Zero<ASizeT>(); stem < left.levels[0].getCount(); ++stem)
                    {
                        highest = max(highest, y(tipOf(left.levels[0], stem)));
                    }
                    Assert::IsTrue(highest <= top + number(1e-4), L"no trunk", LINE_INFO());
                    top = highest;
                    Assert::IsTrue(decay >= 0.03 || leaves == grown.leafCount, L"withered ones hang", LINE_INFO());
                    Assert::IsTrue(decay < 0.1 || leaves == Zero<ASizeT>(), L"bare", LINE_INFO());
                    Assert::IsTrue(decay < 0.3 || counts.back() == Zero<ASizeT>(), L"no twigs", LINE_INFO());
                    Assert::IsTrue(decay > 0.5 || counts[1] == grown.levels[1].getCount(), L"stubs", LINE_INFO());
                    Assert::IsTrue(decay < 0.7 || counts[1] == Zero<ASizeT>(), L"no stubs", LINE_INFO());
                    Assert::IsTrue(decay >= 0.5 || top > number(0.8) * kind.height, L"stands", LINE_INFO());
                    Assert::IsTrue(decay < 0.7 || top < number(11) * kind.trunkRadius, L"a stump", LINE_INFO());
                    checkCarriers(left, number(1e-3));
                }
            }
        }

        TEST_METHOD(shadeTakesTheLowerBranches)
        {
            auto kind = conifer();
            kind.levels[0].bare = Zero<Float>();
            const auto grown = growTree(kind);
            TreeDamage damage;
            damage.shaded = Half<Float>();
            Assert::IsFalse(damage.isNone(), L"a damage", LINE_INFO());
            const auto left = damageTree(grown, damage);
            Assert::AreEqual(Zero<ASizeT>(), left.deadLeafCount, L"it lives", LINE_INFO());
            const auto border = Half<Float>() * kind.height;
            const auto countAbove = [&](const TreeStems& stems)
            {
                auto count = Zero<ASizeT>();
                for (auto stem = Zero<ASizeT>(); stem < stems.getCount(); ++stem)
                {
                    count += y(baseOf(stems, stem)) > border + number(1e-3) ? 1 : 0;
                }
                return count;
            };
            Assert::AreEqual(countAbove(grown.levels[1]), countAbove(left.levels[1]), L"above it all", LINE_INFO());
            Assert::IsTrue(left.levels[1].getCount() < grown.levels[1].getCount(), L"some are gone", LINE_INFO());
            // no leaf on a branch below
            for (auto leaf = Zero<ASizeT>(); leaf < left.leafCount; ++leaf)
            {
                const auto twig = static_cast<ASizeT>(left.leafCarriers.stems[leaf]);
                const auto branch = static_cast<ASizeT>(left.carriers[2].stems[twig]);
                Assert::IsTrue(left.carriers[1].places[branch] >= damage.shaded, L"a leaf in the light", LINE_INFO());
            }
            Assert::IsTrue(left.leafCount > Zero<ASizeT>(), L"leaves", LINE_INFO());
        }

        TEST_METHOD(droughtDriesTheCrownFromTheTop)
        {
            const auto grown = growTree(conifer());
            const auto& places = grown.carriers[1].places;
            const auto& lengths = grown.levels[1].getLengths();
            auto all = Zero<Float>();
            for (auto stem = Zero<ASizeT>(); stem < grown.levels[1].getCount(); ++stem)
            {
                all += sqr(lengths[stem]);
            }
            auto leavesBefore = grown.leafCount;
            for (const auto share : {0.05, 0.2, 0.5, 1.0})
            {
                TreeDamage damage;
                damage.dried = number(share);
                Assert::IsFalse(damage.isNone(), L"a damage", LINE_INFO());
                const auto left = damageTree(grown, damage);
                checkCarriers(left, number(1e-3));
                Assert::AreEqual(grown.levels[0].getCount(), left.levels[0].getCount(), L"it stands", LINE_INFO());
                Assert::AreEqual(grown.levels[1].getCount(), left.levels[1].getCount(), L"at least stubs",
                                 LINE_INFO());
                // the lowest branch that holds no living leaf, and what those above it carried
                std::vector<bool> lives(left.levels[1].getCount());
                const auto branchOf = [&](const ASizeT leaf)
                {
                    const auto twig = static_cast<ASizeT>(left.leafCarriers.stems[leaf]);
                    return static_cast<ASizeT>(left.carriers[2].stems[twig]);
                };
                const auto living = left.leafCount - left.deadLeafCount;
                auto highestLiving = Zero<Float>();
                for (auto leaf = Zero<ASizeT>(); leaf < living; ++leaf)
                {
                    lives[branchOf(leaf)] = true;
                    highestLiving = max(highestLiving, places[branchOf(leaf)]);
                }
                auto dry = Zero<Float>();
                for (auto stem = Zero<ASizeT>(); stem < lives.size(); ++stem)
                {
                    dry += places[stem] > highestLiving ? sqr(lengths[stem]) : Zero<Float>();
                }
                Assert::AreEqual(number(share), dry / all, number(0.03), L"the share of its leaves", LINE_INFO());
                for (auto leaf = living; leaf < left.leafCount; ++leaf)
                {
                    Assert::IsTrue(places[branchOf(leaf)] >= highestLiving, L"withered ones above", LINE_INFO());
                }
                // (a few branches at the top may have lost all of theirs)
                Assert::IsTrue(share < 0.2 || left.deadLeafCount > Zero<ASizeT>(), L"some still hang", LINE_INFO());
                Assert::IsTrue(left.leafCount < leavesBefore, L"fewer and fewer", LINE_INFO());
                leavesBefore = left.leafCount;
                if (share == 1.0)
                {
                    Assert::AreEqual(Zero<ASizeT>(), living, L"none lives", LINE_INFO());
                    continue;
                }
                // both kinds of leaves are materials of its mesh
                const auto shape = conifer().leaves.shape;
                const auto mesh = Mesh::buildTreeMesh(treeFacets(left, shape, conifer().leaves.width));
                Assert::IsTrue(
                    std::ranges::find(mesh->getMaterials(), Mesh::TreeLeavesMaterial, &MeshMaterial::name)
                    != mesh->getMaterials().end(), L"living leaves", LINE_INFO()
                );
                Assert::AreEqual(
                    std::string(left.deadLeafCount > Zero<ASizeT>() ? Mesh::TreeDeadLeavesMaterial
                                                                    : Mesh::TreeLeavesMaterial),
                    mesh->getMaterials().back().name, L"withered leaves", LINE_INFO()
                );
            }
        }

        TEST_METHOD(aStormTearsAShareOfTheBranchesOff)
        {
            const auto grown = growTree(conifer());
            TreeDamage damage;
            for (const auto share : {0.2, 0.5, 1.0})
            {
                damage.tornBranches = number(share);
                const auto left = damageTree(grown, damage);
                Assert::AreEqual(grown.levels[1].getCount(), left.levels[1].getCount(), L"stubs", LINE_INFO());
                auto torn = Zero<ASizeT>();
                for (auto stem = Zero<ASizeT>(); stem < left.levels[1].getCount(); ++stem)
                {
                    torn += left.levels[1].isBroken(stem) ? 1 : 0;
                }
                Assert::AreEqual(
                    share, static_cast<double>(torn) / static_cast<double>(left.levels[1].getCount()), 0.15,
                    L"the share", LINE_INFO()
                );
            }
        }

        TEST_METHOD(aBrokenTrunkHangsFromItsStumpOrLiesBesideIt)
        {
            const auto kind = conifer();
            const auto grown = growTree(kind);
            auto hanging = 0;
            for (const auto seed : {1u, 2u, 3u, 4u, 5u, 6u})
            {
                for (const auto decay : {0.0, 0.2})
                {
                    for (const auto slope : {-10.0, 0.0, 10.0})
                    {
                        auto damage = felled(TreeFall::Snapped);
                        damage.seed = seed;
                        damage.decay = number(decay);
                        damage.groundSlope = number(slope);
                        const auto left = damageTree(grown, damage);
                        const auto& trunks = left.levels[0];
                        Assert::AreEqual(ASizeT{2}, trunks.getCount(), L"two pieces", LINE_INFO());
                        Assert::IsTrue(trunks.isBroken(0) && !trunks.isBroken(1), L"the stump's end", LINE_INFO());
                        Assert::IsTrue(
                            trunks.getBase(0) == StemBase::Ground && trunks.getBase(1) == StemBase::Broken, L"bases",
                            LINE_INFO()
                        );
                        const auto end = tipOf(trunks, 0);
                        Assert::AreEqual(
                            damage.breakHeight * kind.height, y(end), number(0.02) * kind.height, L"broken there",
                            LINE_INFO()
                        );
                        hanging += distance3(end, baseOf(trunks, 1)) < number(1e-3) ? 1 : 0;
                        // it lies the way it fell, its tip near the ground
                        const auto tip = tipOf(trunks, 1);
                        Assert::IsTrue(x(tip) > Half<Float>() * kind.height, L"that way", LINE_INFO());
                        const auto ground = vectorization::sin(number(slope) * Pi<Float>() / number(180))
                            / vectorization::cos(number(slope) * Pi<Float>() / number(180)) * x(tip);
                        Assert::IsTrue(
                            y(tip) > ground - number(0.05) * kind.height && y(tip) < ground + number(0.2) * kind.height,
                            L"on the ground", LINE_INFO()
                        );
                        checkCarriers(left, number(1e-3));
                    }
                }
            }
            Assert::IsTrue(hanging > 0 && hanging < 36, L"some of them hang", LINE_INFO());
        }

        TEST_METHOD(anUprootedTreeLiesOnItsRootPlateAndItsCrown)
        {
            const auto kind = conifer();
            const auto grown = growTree(kind);
            for (const auto direction : {0.0, 90.0, 200.0})
            {
                auto damage = felled(TreeFall::Uprooted);
                damage.direction = number(direction);
                const auto left = damageTree(grown, damage);
                const auto& trunks = left.levels[0];
                Assert::AreEqual(One<ASizeT>(), trunks.getCount(), L"in one piece", LINE_INFO());
                Assert::IsTrue(left.roots.has_value() && left.earth.has_value(), L"its roots", LINE_INFO());
                const auto way = Float4(
                    vectorization::cos(number(direction) * Pi<Float>() / number(180)), Zero<Float>(),
                    vectorization::sin(number(direction) * Pi<Float>() / number(180)), Zero<Float>()
                );
                const auto lies = tipOf(trunks, 0) - baseOf(trunks, 0);
                Assert::IsTrue(dot3(lies, way) > number(0.97) * length3(lies), L"that way", LINE_INFO());
                Assert::AreEqual(
                    Half<Float>() * damage.rootRadius, y(baseOf(trunks, 0)), number(0.15), L"on its plate", LINE_INFO()
                );
                Assert::IsTrue(y(tipOf(trunks, 0)) > number(-0.05), L"above the ground", LINE_INFO());
                // the roots stand up around the trunk's foot
                auto highest = Zero<Float>();
                for (auto root = Zero<ASizeT>(); root < left.roots->getCount(); ++root)
                {
                    const auto end = tipOf(*left.roots, root);
                    highest = max(highest, y(end));
                    Assert::IsTrue(
                        distance3(end, baseOf(trunks, 0)) < number(1.7) * damage.rootRadius, L"near it", LINE_INFO()
                    );
                }
                Assert::IsTrue(highest > damage.rootRadius, L"high", LINE_INFO());
                checkCarriers(left, number(1e-3));
                // turned, not bent: directions and upper sides stay across each other
                for (auto leaf = Zero<ASizeT>(); leaf < left.leafCount; ++leaf)
                {
                    Assert::AreEqual(One<Float>(), length3(left.leafDirections.one(leaf)), number(1e-3), L"length",
                                     LINE_INFO());
                    Assert::AreEqual(
                        Zero<Float>(), dot3(left.leafDirections.one(leaf), left.leafNormals.one(leaf)), number(1e-3),
                        L"across", LINE_INFO()
                    );
                }
            }
        }

        // Bracket fungi on a dead trunk: more and larger ones the longer it rots, level on one that stands and on one
        // that lies, out of the bark, their upper sides facing up and their lower ones down
        TEST_METHOD(fungiGrowLevelOutOfADeadTrunk)
        {
            const auto grown = growTree(conifer());
            for (const auto fall : {TreeFall::Standing, TreeFall::Uprooted})
            {
                auto before = Zero<ASizeT>();
                for (const auto decay : {0.0, 0.1, 0.3})
                {
                    auto damage = felled(fall);
                    damage.decay = number(decay);
                    damage.fungi = number(8);
                    const auto left = damageTree(grown, damage);
                    Assert::IsTrue(left.brackets.size() >= before, L"more of them", LINE_INFO());
                    before = left.brackets.size();
                    const auto& trunk = left.levels.front();
                    for (const auto& bracket : left.brackets)
                    {
                        Assert::AreEqual(Zero<Float>(), y(bracket.outwards), number(1e-5), L"level", LINE_INFO());
                        Assert::AreEqual(One<Float>(), length3(bracket.outwards), number(1e-5), L"a way", LINE_INFO());
                        Assert::IsTrue(bracket.radius <= number(0.1401), L"no larger", LINE_INFO());
                        // how far its rim and its middle are from the trunk's middle line
                        const auto away = [&trunk](const Float4& point)
                        {
                            auto nearest = std::numeric_limits<Float>::max();
                            auto radius = Zero<Float>();
                            for (auto ring = Zero<ASizeT>(); ring < trunk.getSegments(); ++ring)
                            {
                                const auto at = ring * trunk.getStride();
                                const auto from = trunk.getPoints().one(at);
                                const auto along = trunk.getPoints().one(at + trunk.getStride()) - from;
                                const auto share = clamp(
                                    dot3(point - from, along) / dot3(along, along), Zero<Float>(), One<Float>()
                                );
                                if (const auto distance = distance3(point, from + along * Float4(share));
                                    distance < nearest)
                                {
                                    nearest = distance;
                                    radius = mix(
                                        trunk.getRingRadii()[at], trunk.getRingRadii()[at + trunk.getStride()], share
                                    );
                                }
                            }
                            return nearest - radius;
                        };
                        Assert::IsTrue(away(bracket.middle) < number(1e-3), L"begins in the bark", LINE_INFO());
                        Assert::IsTrue(
                            away(bracket.middle + bracket.outwards * Float4(bracket.radius)) > Zero<Float>(),
                            L"comes out of it", LINE_INFO()
                        );
                    }
                    const auto facets = treeFacets(left, LeafShape::Needle, number(0.1));
                    const auto first = facets.barkFacets + facets.woodFacets + facets.earthFacets;
                    constexpr ASizeT PerSegment = 4;
                    for (auto facet = Zero<ASizeT>(); facet < facets.fungusFacets; ++facet)
                    {
                        const auto& corners = facets.indices[first + facet];
                        const auto& a = facets.vertices[x(corners)];
                        const auto height = y(cross3(facets.vertices[y(corners)] - a, facets.vertices[z(corners)] - a));
                        Assert::IsTrue(
                            facet % PerSegment == PerSegment - One<ASizeT>() ? height < Zero<Float>()
                                                                             : height > Zero<Float>(),
                            L"faces outwards", LINE_INFO()
                        );
                    }
                }
                Assert::IsTrue(before > static_cast<ASizeT>(10), L"some", LINE_INFO());
            }
            // no end of them is no end of memory
            auto endless = decayed(0.4);
            endless.fungi = std::numeric_limits<Float>::max();
            const auto most = damageTree(grown, endless).brackets.size();
            Assert::IsTrue(most <= static_cast<ASizeT>(20001), L"capped", LINE_INFO());
        }

        TEST_METHOD(facetsTellTheBarkFromTheWoodTheEarthAndTheLeaves)
        {
            const auto kind = conifer();
            const auto grown = growTree(kind);
            for (const auto fall : {TreeFall::Standing, TreeFall::Snapped, TreeFall::Uprooted})
            {
                for (const auto decay : {0.0, 0.05, 0.4})
                {
                    auto damage = felled(fall);
                    damage.decay = number(decay);
                    damage.tornBranches = number(0.3);
                    damage.fungi = number(4);
                    const auto left = damageTree(grown, damage);
                    const auto facets = treeFacets(left, kind.leaves.shape, kind.leaves.width);
                    Assert::AreEqual(
                        facets.indices.size(),
                        facets.barkFacets + facets.woodFacets + facets.earthFacets + facets.fungusFacets
                        + left.leafCount * facetsPerLeaf(kind.leaves.shape), L"all of them", LINE_INFO()
                    );
                    Assert::AreEqual(facets.indices.size(), facets.texCoords.size(), L"coordinates", LINE_INFO());
                    Assert::IsTrue(facets.woodFacets > Zero<ASizeT>(), L"broken wood", LINE_INFO());
                    Assert::IsTrue(
                        (facets.earthFacets > Zero<ASizeT>()) == (fall == TreeFall::Uprooted), L"earth", LINE_INFO()
                    );
                    for (const auto& facet : facets.indices)
                    {
                        Assert::IsTrue(
                            allTrue(facet < UInt3(static_cast<UInt_32>(facets.vertices.size()))), L"a vertex",
                            LINE_INFO()
                        );
                    }
                    for (const auto& vertex : facets.vertices)
                    {
                        Assert::IsTrue(
                            std::isfinite(x(vertex)) && std::isfinite(y(vertex)) && std::isfinite(z(vertex))
                            && w(vertex) == One<Float>(), L"a point", LINE_INFO()
                        );
                    }
                    // the materials by their names, each where the tree has it
                    const auto mesh = Mesh::buildTreeMesh(facets);
                    std::vector<std::string> expected{Mesh::TreeWoodMaterial};
                    if (fall == TreeFall::Uprooted)
                    {
                        expected.emplace_back(Mesh::TreeEarthMaterial);
                    }
                    Assert::IsTrue((facets.fungusFacets > Zero<ASizeT>()) == (decay > 0.1), L"fungi", LINE_INFO());
                    if (facets.fungusFacets > Zero<ASizeT>())
                    {
                        expected.emplace_back(Mesh::TreeFungiMaterial);
                    }
                    if (left.leafCount > Zero<ASizeT>())
                    {
                        expected.emplace_back(
                            decay > 0.0 ? Mesh::TreeDeadLeavesMaterial : Mesh::TreeLeavesMaterial
                        );
                    }
                    std::vector<std::string> names;
                    for (const auto& material : mesh->getMaterials())
                    {
                        names.push_back(material.name);
                    }
                    Assert::IsTrue(expected == names, L"materials", LINE_INFO());
                }
            }
        }
    };
}
