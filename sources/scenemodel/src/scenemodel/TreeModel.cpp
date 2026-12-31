#include "scenemodel/TreeModel.h"
#include "../stdafx.h"

namespace scenemodel
{
    std::vector<TreeBranchesModel> TreeModel::limbsAndTwigs()
    {
        return {
            {
                .count = 32,
                .bare = static_cast<Float>(0.25),
                .length = static_cast<Float>(0.4),
                .lengthVariation = static_cast<Float>(0.15),
                .angle = static_cast<Float>(75),
                .tipAngle = static_cast<Float>(35),
                .angleVariation = static_cast<Float>(10),
                .bend = static_cast<Float>(0.25),
                .wobble = static_cast<Float>(45),
            },
            {
                .count = 20,
                .bare = static_cast<Float>(0.15),
                .length = static_cast<Float>(0.4),
                .lengthVariation = static_cast<Float>(0.2),
                .tipAngle = static_cast<Float>(40),
                .angleVariation = static_cast<Float>(15),
                .bend = static_cast<Float>(0.1),
                .wobble = static_cast<Float>(40),
            },
        };
    }
}
