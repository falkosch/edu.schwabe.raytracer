#pragma once

#include "PlantModel.h"
#include "TreePreset.h"

namespace scenemodel
{
    // The tree of the kind with its bark and its leaves, in metres
    [[nodiscard]] PlantModel treePreset(TreePreset preset);
}
