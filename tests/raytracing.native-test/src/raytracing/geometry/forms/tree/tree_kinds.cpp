#include "tree_kinds.h"
#include "raytracing_tests.h"

namespace raytracer::test
{
    TreeParameters broadleaf()
    {
        TreeParameters tree;
        tree.forks = 2;
        tree.bend = static_cast<Float>(0.3);
        TreeBranches limbs;
        limbs.count = 12;
        limbs.bare = static_cast<Float>(0.25);
        limbs.lengthVariation = static_cast<Float>(0.2);
        limbs.angleVariation = static_cast<Float>(10);
        limbs.bend = static_cast<Float>(0.2);
        limbs.wobble = static_cast<Float>(30);
        auto twigs = limbs;
        twigs.count = 9;
        twigs.length = static_cast<Float>(0.4);
        tree.levels = {limbs, twigs};
        tree.leaves.count = 10;
        return tree;
    }

    std::vector<TreeParameters> treeKinds()
    {
        auto conifer = broadleaf();
        conifer.forks = 0;
        conifer.crown = CrownShape::Cone;
        conifer.levels[0].count = 30;
        conifer.levels[0].perWhorl = 5;
        conifer.levels[0].angle = static_cast<Float>(100);
        conifer.levels[1].arrangement = BranchArrangement::Flat;
        conifer.leaves.shape = LeafShape::Needle;
        conifer.leaves.width = static_cast<Float>(0.1);

        TreeParameters fern;
        fern.stems = 21;
        fern.height = One<Float>();
        fern.trunkRadius = static_cast<Float>(0.01);
        fern.lean = static_cast<Float>(40);
        fern.leanVariation = static_cast<Float>(10);
        fern.bend = static_cast<Float>(-0.4);
        fern.leaves.shape = LeafShape::Lobed;
        fern.leaves.arrangement = BranchArrangement::Flat;
        fern.leaves.facing = Zero<Float>();

        auto weeping = broadleaf();
        weeping.crown = CrownShape::Flame;
        weeping.levels[1].bend = NegativeOne<Float>();
        weeping.leaves.bend = NegativeOne<Float>();
        weeping.leaves.facing = One<Float>();
        weeping.leaves.share = Half<Float>();

        TreeParameters pole;
        pole.leaves.count = 0;
        pole.wobble = Zero<Float>();
        pole.detail = 3;
        return {broadleaf(), conifer, fern, weeping, pole};
    }
}
