#include "scenemodel/tree_compilation.h"
#include "../stdafx.h"

#include "scenemodel/tree_damage.h"

#include <algorithm>

namespace scenemodel
{
    namespace
    {
        [[nodiscard]] UInt_32 countOf(const int count, const int least = 0,
                                      const int most = TreeModel::MaxCount) noexcept
        {
            return static_cast<UInt_32>(std::clamp(count, least, most));
        }

        [[nodiscard]] Float shareOf(const Float share) noexcept
        {
            return clamp(share, Zero<Float>(), One<Float>());
        }

        [[nodiscard]] Float bendOf(const Float bend) noexcept
        {
            return clamp(bend, NegativeOne<Float>(), One<Float>());
        }

        [[nodiscard]] raytracer::TreeBranches compileBranches(const TreeBranchesModel& model) noexcept
        {
            raytracer::TreeBranches branches;
            branches.count = countOf(model.count);
            branches.perWhorl = countOf(model.perWhorl, 1);
            branches.arrangement = model.arrangement;
            branches.bare = shareOf(model.bare);
            branches.length = max(model.length, Zero<Float>());
            branches.lengthVariation = shareOf(model.lengthVariation);
            branches.angle = model.angle;
            branches.tipAngle = model.tipAngle;
            branches.angleVariation = model.angleVariation;
            branches.turn = model.turn;
            branches.bend = bendOf(model.bend);
            branches.wobble = model.wobble;
            return branches;
        }

        [[nodiscard]] raytracer::TreeLeaves compileLeaves(const TreeLeavesModel& model) noexcept
        {
            raytracer::TreeLeaves leaves;
            leaves.shape = model.shape;
            leaves.count = countOf(model.count);
            leaves.share = shareOf(model.share);
            leaves.arrangement = model.arrangement;
            leaves.bare = shareOf(model.bare);
            leaves.size = max(model.size, Zero<Float>());
            leaves.sizeVariation = shareOf(model.sizeVariation);
            leaves.width = max(model.width, Zero<Float>());
            leaves.angle = model.angle;
            leaves.angleVariation = model.angleVariation;
            leaves.bend = bendOf(model.bend);
            leaves.facing = shareOf(model.facing);
            return leaves;
        }
    }

    raytracer::TreeParameters compileTree(const TreeModel& model)
    {
        raytracer::TreeParameters parameters;
        parameters.seed = static_cast<UInt_32>(model.seed);
        parameters.height = model.height;
        parameters.trunkRadius = model.trunkRadius;
        parameters.flare = max(model.flare, Zero<Float>());
        parameters.stems = countOf(model.stems, 1);
        parameters.stemVariation = shareOf(model.stemVariation);
        parameters.lean = model.lean;
        parameters.leanVariation = model.leanVariation;
        parameters.forks = countOf(model.forks, 0, TreeModel::MaxForks);
        parameters.forkAngle = model.forkAngle;
        parameters.bend = bendOf(model.bend);
        parameters.wobble = model.wobble;
        parameters.crown = model.crown;
        parameters.thinning = max(model.thinning, Zero<Float>());
        for (const auto& level : model.branches)
        {
            parameters.levels.push_back(compileBranches(level));
        }
        parameters.leaves = compileLeaves(model.leaves);
        parameters.detail = countOf(model.detail, 1, TreeModel::MaxDetail);
        if (const auto damage = treeDamage(model, TreeChances{.seed = parameters.seed}); !damage.isNone())
        {
            parameters.damage = damage;
        }
        return parameters;
    }
}
