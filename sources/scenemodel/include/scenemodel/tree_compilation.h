#pragma once

#include "TreeModel.h"

#include <raytracing/geometry/forms/tree/TreeParameters.h>

namespace scenemodel
{
    // What the raytracer grows the tree from, its values brought into the range it takes
    [[nodiscard]] raytracer::TreeParameters compileTree(const TreeModel& model);
}
